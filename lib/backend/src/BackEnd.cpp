/*
Copyright 2024 Massimo Fioravanti

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

	 http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
*/
#include "rlc/backend/BackEnd.hpp"

#include <clang/Driver/Job.h>
#include <string>
#include <vector>

#include "clang/Basic/Version.h"
#include "clang/Driver/Compilation.h"
#include "clang/Driver/Driver.h"
#include "clang/Driver/Tool.h"
#include "lld/Common/CommonLinkerContext.h"
#include "lld/Common/Driver.h"
#include "llvm/Analysis/TargetLibraryInfo.h"
#include "llvm/Bitcode/BitcodeReader.h"
#include "llvm/Bitcode/BitcodeWriter.h"
#include "llvm/CodeGen/CommandFlags.h"
#include "llvm/CodeGen/MachineModuleInfo.h"
#include "llvm/Transforms/Utils/SplitModule.h"
#include "llvm/IR/AutoUpgrade.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/PassManager.h"
#include "llvm/InitializePasses.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Pass.h"
#include "llvm/PassRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Plugins/PassPlugin.h"
#include "llvm/Passes/StandardInstrumentations.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/FileUtilities.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Process.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/ThreadPool.h"
#include "llvm/Support/Threading.h"
#include "llvm/Support/ToolOutputFile.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/Transforms/Instrumentation/SanitizerCoverage.h"
#include "llvm/Transforms/Utils/Mem2Reg.h"
#include "mlir/Conversion/FuncToLLVM/ConvertFuncToLLVMPass.h"
#include "mlir/Target/LLVMIR/Dialect/Builtin/BuiltinToLLVMIRTranslation.h"
#include "mlir/Target/LLVMIR/Dialect/LLVMIR/LLVMToLLVMIRTranslation.h"
#include "mlir/Target/LLVMIR/Export.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
using namespace llvm;
using namespace std;
LLD_HAS_DRIVER(coff)

namespace mlir::rlc
{

	void initLLVM()
	{
		using namespace llvm;
		InitializeAllTargets();
		InitializeAllTargetMCs();
		InitializeAllAsmPrinters();
		InitializeAllAsmParsers();

		PassRegistry &Registry = *llvm::PassRegistry::getPassRegistry();
		initializeCore(Registry);

		initializeScalarOpts(Registry);
		initializeVectorization(Registry);
		initializeIPO(Registry);
		initializeAnalysis(Registry);
		initializeTransformUtils(Registry);
		initializeInstCombine(Registry);
		initializeTarget(Registry);
		// For codegen passes, only passes that do IR to IR transformation are
		// supported.
		initializeExpandIRInstsLegacyPassPass(Registry);
		initializeAtomicExpandLegacyPass(Registry);
		initializeWinEHPreparePass(Registry);
		initializeSafeStackLegacyPassPass(Registry);
		initializeSjLjEHPreparePass(Registry);
		initializePreISelIntrinsicLoweringLegacyPassPass(Registry);
		initializeGlobalMergePass(Registry);
		initializeIndirectBrExpandLegacyPassPass(Registry);
		initializeInterleavedLoadCombinePass(Registry);
		initializeInterleavedAccessPass(Registry);
		initializeUnreachableBlockElimLegacyPassPass(Registry);
		initializeExpandReductionsPass(Registry);
		initializeWasmEHPreparePass(Registry);
		initializeWriteBitcodePassPass(Registry);
	}
}	 // namespace mlir::rlc

static void addFuzzerInstrumentationPass(llvm::ModulePassManager &MPM)
{
	SanitizerCoverageOptions opts;
	opts.CoverageType = llvm::SanitizerCoverageOptions::SCK_Edge;
	opts.IndirectCalls = true;
	opts.Inline8bitCounters = true;
	opts.TraceCmp = true;
	opts.PCTable = true;
	MPM.addPass(SanitizerCoveragePass(opts));
}

class AddWindowsDLLExportPass: public PassInfoMixin<AddWindowsDLLExportPass>
{
	public:
	PreservedAnalyses run(Function &F, FunctionAnalysisManager &AM)
	{
		if (F.getName().starts_with("rl__") or F.getName().starts_with("rl_m__"))
			return PreservedAnalyses::none();

		F.setDLLStorageClass(llvm::GlobalValue::DLLExportStorageClass);
		return PreservedAnalyses::none();
	};
};

static const bool printTimings = false;

static void runOptimizer(
		llvm::Module &M,
		bool optimize,
		bool linkAgainsFuzzer,
		bool targetIsWindows)
{
	llvm::PassInstrumentationCallbacks PIC;
	llvm::StandardInstrumentations SI(M.getContext(), /*DebugLogging=*/false);
	SI.registerCallbacks(PIC, nullptr);

	std::unique_ptr<llvm::TimePassesHandler> TimePasses =
			std::make_unique<llvm::TimePassesHandler>(true);

	TimePasses->setOutStream(llvm::errs());
	if (printTimings)
		TimePasses->registerCallbacks(PIC);

	// Create the analysis managers.
	LoopAnalysisManager LAM;
	FunctionAnalysisManager FAM;
	CGSCCAnalysisManager CGAM;
	ModuleAnalysisManager MAM;

	// Create the new pass manager builder.
	// Take a look at the PassBuilder constructor parameters for more
	// customization, e.g. specifying a TargetMachine or various debugging
	// options.
	PassBuilder PB(nullptr, llvm::PipelineTuningOptions(), std::nullopt, &PIC);

	// Register all the basic analyses with the managers.
	PB.registerModuleAnalyses(MAM);
	PB.registerCGSCCAnalyses(CGAM);
	PB.registerFunctionAnalyses(FAM);
	PB.registerLoopAnalyses(LAM);
	PB.crossRegisterProxies(LAM, FAM, CGAM, MAM);

	// Create the pass manager.
	// This one corresponds to a typical -O2 optimization pipeline.
	if (optimize)
	{
		ModulePassManager passManager;
		FunctionPassManager functionPassManager;
		if (targetIsWindows)
			functionPassManager.addPass(AddWindowsDLLExportPass());
		functionPassManager.addPass(llvm::PromotePass());
		passManager.addPass(
				createModuleToFunctionPassAdaptor(std::move(functionPassManager)));
		passManager.run(M, MAM);

		// After optimizing, as clang does. The calls that it adds to each branch
		// and comparison would otherwise keep the code from being optimized.
		if (linkAgainsFuzzer and not targetIsWindows)
			PB.registerOptimizerLastEPCallback(
					[](ModulePassManager &manager, auto &&...) {
						addFuzzerInstrumentationPass(manager);
					});
		PB.buildPerModuleDefaultPipeline(OptimizationLevel::O2).run(M, MAM);
	}
	else
	{
		ModulePassManager MPM = PB.buildO0DefaultPipeline(
				OptimizationLevel::O0, ThinOrFullLTOPhase::None);
		if (targetIsWindows)
			MPM.addPass(createModuleToFunctionPassAdaptor(AddWindowsDLLExportPass()));
		if (linkAgainsFuzzer and not targetIsWindows)
			addFuzzerInstrumentationPass(MPM);
		MPM.run(M, MAM);
	}

	if (printTimings)
		TimePasses->print();
}

struct mlir::rlc::TargetInfoImpl
{
	public:
	TargetInfoImpl(std::string triple, bool shared, bool optimize, size_t jobs)
			: triple(triple),
				optimize(
						// without optimizations, build fast as clang -O0 does
						optimize ? CodeGenOptLevel::Aggressive : CodeGenOptLevel::None),
				// linkers make position independent executables by default. In
				// webassembly it is only for libraries loaded at run time.
				reloc(
						shared or not this->triple.isWasm() ? llvm::Reloc::PIC_
																							 : llvm::Reloc::Static),
				shared(shared)
	{
		std::string Error;
		target = llvm::TargetRegistry::lookupTarget("", this->triple, Error);
		assert(target);
		options = llvm::codegen::InitTargetOptionsFromCodeGenFlags(this->triple);

        for (size_t i = 0; i != jobs; i++){
		    auto *Ptr = target->createTargetMachine(
				this->triple,
				"",
				"",
				options,
				reloc,
				// the one of the target, as clang does. The large one makes every
				// call indirect, which is slower to compile and to run.
				std::nullopt,
				this->optimize);
		    targetMachine.push_back( unique_ptr<TargetMachine>(Ptr));

		    datalayout.push_back(
				std::make_unique<llvm::DataLayout>(targetMachine.back()->createDataLayout()));

        }
	}

	llvm::Triple triple;
	llvm::CodeGenOptLevel optimize;
	llvm::Reloc::Model reloc;
	bool shared;
	const llvm::Target *target;
	llvm::TargetOptions options;
    llvm::SmallVector<std::unique_ptr<llvm::TargetMachine>>  targetMachine;
	llvm::SmallVector<std::unique_ptr<llvm::DataLayout>>  datalayout;
};

mlir::rlc::TargetInfo::TargetInfo(
		std::string triple, bool shared, bool optimize, size_t jobs)
{
	pimpl = new TargetInfoImpl(triple, shared, optimize, jobs);
}

mlir::rlc::TargetInfo &mlir::rlc::TargetInfo::operator==(TargetInfo &&other)
{
	if (this == &other)
		return *this;
	delete pimpl;
	pimpl = other.pimpl;
	other.pimpl = nullptr;
	return *this;
}

mlir::rlc::TargetInfo::~TargetInfo() { delete pimpl; }

bool mlir::rlc::TargetInfo::isMacOS() const
{
	return pimpl->triple.isOSDarwin();
}

bool mlir::rlc::TargetInfo::isWindows() const
{
	return pimpl->triple.isOSWindows();
}

llvm::Triple mlir::rlc::TargetInfo::triple() const { return pimpl->triple; }

std::string mlir::rlc::TargetInfo::tripleToString() const
{
	return pimpl->triple.getTriple();
}

const llvm::DataLayout &mlir::rlc::TargetInfo::getDataLayout(size_t threadIndex) const
{
	return *pimpl->datalayout[threadIndex];
}

bool mlir::rlc::TargetInfo::optimize() const
{
	return pimpl->optimize != llvm::CodeGenOptLevel::None;
}

bool mlir::rlc::TargetInfo::isShared() const
{
	return pimpl->shared;
}

static void compile(
        size_t threadID,
		const mlir::rlc::TargetInfo &info,
		std::unique_ptr<llvm::Module> M,
		llvm::raw_pwrite_stream &OS)
{
	std::string Error;

	M->setDataLayout(*info.pimpl->datalayout[threadID]);
	llvm::UpgradeDebugInfo(*M);

	auto &LLVMTM = *info.pimpl->targetMachine[threadID];
	auto *MMIWP = new MachineModuleInfoWrapperPass(&LLVMTM);

	llvm::legacy::PassManager manager;
	llvm::TargetLibraryInfoImpl TLII(Triple(M->getTargetTriple()));

	manager.add(new TargetLibraryInfoWrapperPass(TLII));

	bool Err = LLVMTM.addPassesToEmitFile(
			manager, OS, nullptr, llvm::CodeGenFileType::ObjectFile, true, MMIWP);
	assert(not Err);
	manager.run(*M);
	OS.flush();
}

// where clang keeps its runtime libraries when it is of the version rlc is
// built with
static std::string defaultResourceDir(llvm::StringRef clangPath)
{
	auto binDir = llvm::sys::path::parent_path(clangPath);
	auto installDir = llvm::sys::path::parent_path(binDir);
	llvm::SmallString<128> resourceDir;
	llvm::sys::path::append(
			resourceDir, installDir, "lib", "clang", CLANG_VERSION_MAJOR_STRING);
	return resourceDir.str().str();
}

// where clang says it keeps its runtime libraries, or nothing if it does not
// answer
static std::string askResourceDir(llvm::StringRef clangPath)
{
	llvm::SmallString<128> answer;
	if (llvm::sys::fs::createTemporaryFile("rlc-resource-dir", "txt", answer))
		return "";
	llvm::FileRemover remover(answer);

	std::optional<llvm::StringRef> redirects[] = { std::nullopt,
																								 answer.str(),
																								 std::nullopt };
	if (llvm::sys::ExecuteAndWait(
					clangPath, { clangPath, "--print-resource-dir" }, {}, redirects) != 0)
		return "";
	auto content = llvm::MemoryBuffer::getFile(answer);
	if (not content)
		return "";
	return (*content)->getBuffer().trim().str();
}

static mlir::LogicalResult getLinkerInvocation(
		llvm::StringRef clangPath,
		const std::string& resourceDir,
		llvm::ArrayRef<string> clangInvocation,
		llvm::StringRef triple,
		bool targetWindows,
		bool targetMac,
		bool verbose)
{
	if (verbose)
	{
		for (const auto &Arg : clangInvocation)
			llvm::errs() << Arg << " ";
		llvm::errs() << "\n";
	}
	llvm::SmallVector<const char *, 4> args;
	for (auto &arg : clangInvocation)
		args.push_back(arg.data());
	llvm::IntrusiveRefCntPtr<llvm::vfs::OverlayFileSystem> VFS =
			new llvm::vfs::OverlayFileSystem(llvm::vfs::getRealFileSystem());
	llvm::IntrusiveRefCntPtr diagIds(new clang::DiagnosticIDs());
	auto opts = clang::DiagnosticOptions();
	clang::DiagnosticsEngine engine(diagIds, opts);
	engine.setClient(new clang::DiagnosticConsumer(), true);
	clang::driver::Driver driver(
			clangInvocation[0], triple, engine, "clang LLVM Compiler", VFS);
	driver.setCheckInputsExist(false);
	driver.ResourceDir = resourceDir;
	if (targetMac and not llvm::sys::Process::GetEnv("SDKROOT"))
	{
		if (llvm::sys::fs::exists(
						"/Applications/Xcode.app/Contents/Developer/Platforms/"
						"MacOSX.platform/Developer/SDKs/MacOSX.sdk"))
			driver.SysRoot = "/Applications/Xcode.app/Contents/Developer/Platforms/"
											 "MacOSX.platform/Developer/SDKs/MacOSX.sdk";
		else if (llvm::sys::fs::exists(
								 "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk"))
			driver.SysRoot = "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk";
		else
		{
			llvm::errs() << "could not find SDKROOT, set it with export "
											"SDKROOT=$(xcrun --sdk macosx --show-sdk-path)";
		}
	}

	std::unique_ptr<clang::driver::Compilation> C(driver.BuildCompilation(args));
	if (!C)
	{
		llvm::errs()
				<< "Interal compiler error, could not create clang compilation\n";
		return mlir::failure();
	}

	const clang::driver::JobList &Jobs = C->getJobs();
	const clang::driver::Command *LinkCommand = nullptr;

	for (const auto &Job : Jobs)
	{
		if (llvm::StringRef(Job.getCreator().getName()).contains("Linker"))
		{
			LinkCommand = &Job;
			break;
		}
	}

	if (!LinkCommand)
	{
		llvm::errs()
				<< "Interal compiler error, could not deduce proper linker command\n";
		return mlir::failure();
	}

	// The driver falls back to a path that does not exist when it does not find
	// a runtime library, such as the one of the address sanitizer.
	for (llvm::StringRef arg : LinkCommand->getArguments())
	{
		// on windows some of them are the value of this flag
		arg.consume_front_insensitive("-wholearchive:");
		if (not llvm::sys::path::is_absolute(arg) or
				not llvm::sys::path::filename(arg).contains("clang_rt.") or
				llvm::sys::fs::exists(arg))
			continue;
		llvm::errs() << "error: could not find "
								 << llvm::sys::path::filename(arg) << ", a runtime library of "
								 << clangPath << ", in " << resourceDir
								 << ". Install the runtime libraries of that clang, which some "
										"distributions package separately, as libclang-rt-dev, or "
										"select another clang with --clang\n";
		return mlir::failure();
	}

	if (verbose)
	{
		llvm::errs() << LinkCommand->getExecutable() << " ";
		for (const auto &Arg : LinkCommand->getArguments())
			llvm::errs() << Arg << " ";
		llvm::errs() << "\n";
	}

	// on windows invoke lld in process, because we can't assume lld is
	// installed
	if (targetWindows)
	{
		std::vector<const char *> LinkerArgs;
		LinkerArgs.push_back("lld");
		for (const auto &Arg : LinkCommand->getArguments())
		{
			LinkerArgs.push_back(Arg);
		}
		bool linked = lld::coff::link(
				LinkerArgs, llvm::outs(), llvm::errs(), false, false);
		// releases what lld allocated and the files it opened
		lld::CommonLinkerContext::destroy();
		if (not linked)
		{
			llvm::errs() << "error: linking failed\n";
			return mlir::failure();
		}
	}
	else
	{
		bool failed = false;
		std::string Error;
		int exitCode = LinkCommand->Execute({}, &Error, &failed);
		if (failed or exitCode != 0)
		{
			if (not Error.empty())
				llvm::errs() << Error << "\n";
			llvm::errs() << "error: linking failed\n";
			return mlir::failure();
		}
	}

	return mlir::success();
}

static int linkLibraries(
		llvm::MutableArrayRef<std::unique_ptr<llvm::ToolOutputFile>> libraries,
		llvm::StringRef clangPath,
		llvm::StringRef outputFile,
		bool shared,
		bool emitSanitizerInstrumentation,
		bool linkAgainstFuzzer,
		const std::vector<std::string> &extraObjectFiles,
		const std::vector<std::string> &rpaths,
		llvm::StringRef installName,
		const mlir::rlc::TargetInfo &info,
		bool verbose)
{
	auto maybeRealPath =
			llvm::errorOrToExpected(llvm::sys::findProgramByName(clangPath));

	if ((emitSanitizerInstrumentation or linkAgainstFuzzer) and
			(!maybeRealPath or !llvm::sys::fs::can_execute(*maybeRealPath)))
	{
		if (!maybeRealPath)
			llvm::consumeError(maybeRealPath.takeError());
		llvm::errs() << "error: cannot execute Clang '" << clangPath
								 << "' for --fuzzer or --sanitize. Install Clang and its "
										"compiler-rt runtimes or pass --clang /path/to/clang\n";
		return -1;
	}

	if (!maybeRealPath)
	{
		llvm::consumeError(maybeRealPath.takeError());
		maybeRealPath = "clang";
	}

	auto realPath = *maybeRealPath;

	std::string Errors;
	llvm::SmallVector<std::string, 4> argSource;
	argSource.push_back("clang");
    for (auto& library : libraries)
	    argSource.push_back(library->getFilename().str());
	argSource.push_back("--target=" + info.tripleToString());
	if (info.isWindows())
	{
		argSource.push_back("-fuse-ld=lld");
		argSource.push_back("-nostdlib");
		argSource.push_back("-nodefaultlibs");
		argSource.push_back("-Wl,-nodefaultlib");
		argSource.push_back("-Wl,-subsystem:console");
		argSource.push_back("-O2");
	}
	else if (not info.isMacOS())
		argSource.push_back("-lm");
	else
	{
		argSource.push_back("-undefined");
		argSource.push_back("dynamic_lookup");
	}

	argSource.push_back("-o");
	if (shared)
	{
		if (info.isWindows())
		{
			if (outputFile.ends_with(".dll"))
				argSource.push_back(outputFile.str());
			else
				argSource.push_back(outputFile.str() + ".dll");
		}
		else
		{
			argSource.push_back(outputFile.str());
			if (not info.isMacOS())
				argSource.push_back("-fPIE");
		}
		argSource.push_back("--shared");
		if (info.isMacOS() and not installName.empty())
		{
			argSource.push_back("-install_name");
			argSource.push_back(installName.str());
		}
	}
	else
	{
		if (info.isWindows())
		{
			if (outputFile.ends_with(".exe"))
				argSource.push_back(outputFile.str());
			else
				argSource.push_back(outputFile.str() + ".exe");
		}
		else
		{
			argSource.push_back(outputFile.str());
			argSource.push_back("-no-pie");
		}
	}
	if ((emitSanitizerInstrumentation or linkAgainstFuzzer))
	{
		std::string arg("-fsanitize=");
		if (emitSanitizerInstrumentation)
			arg += "address";
		if (emitSanitizerInstrumentation and linkAgainstFuzzer)
			arg += ",";
		if (linkAgainstFuzzer)
			arg += "fuzzer";
		argSource.push_back(arg);
	}

	// On macOS libFuzzer is built with the headers of the libc++ of LLVM, and
	// uses symbols that the older libc++ of the system may not have. Link the
	// one installed next to clang, if there is one.
	if (linkAgainstFuzzer and info.isMacOS())
	{
		llvm::SmallString<128> libDir(realPath);
		llvm::sys::fs::make_absolute(libDir);
		llvm::sys::path::remove_filename(libDir);
		llvm::sys::path::append(libDir, "..", "lib");
		llvm::sys::path::remove_dots(libDir, true);
		if (llvm::sys::fs::exists(libDir + "/libc++.dylib"))
		{
			argSource.push_back(("-L" + libDir).str());
			argSource.push_back(("-Wl,-rpath," + libDir).str());
		}
	}

	for (auto extraObject : extraObjectFiles)
		argSource.push_back(extraObject);

	// only the runtimes of the sanitizers and of the fuzzer depend on which
	// clang is installed, do not run it otherwise
	std::string resourceDir;
	if (emitSanitizerInstrumentation or linkAgainstFuzzer)
		resourceDir = askResourceDir(realPath);
	if (resourceDir.empty())
		resourceDir = defaultResourceDir(realPath);

	if (getLinkerInvocation(
					*maybeRealPath,
					resourceDir,
					argSource,
					info.pimpl->triple.str(),
					info.isWindows(),
					info.isMacOS(),
					verbose)
					.failed())
		return -1;

	Errors.clear();
	auto perms = llvm::cantFail(
			llvm::errorOrToExpected(llvm::sys::fs::getPermissions(outputFile)));
	llvm::sys::fs::setPermissions(
			outputFile, llvm::sys::fs::perms::owner_exe | perms);
	return 0;
}

static bool optimizeAndCompile(std::unique_ptr<llvm::Module>&  Module, 
        llvm::ToolOutputFile& library,
        error_code& errorCompile,
		const mlir::rlc::TargetInfo* targetInfo,
        bool emitSanitizer,
		bool emitFuzzer,
        bool dumpIR,
        llvm::raw_ostream* OS,
        size_t threadID
        ) {
			runOptimizer(
					*Module,
					targetInfo->optimize(),
					emitFuzzer,
					targetInfo->isWindows());

			if (dumpIR)
				return true;

			if (errorCompile)
				return false;

			compile(threadID, *targetInfo, std::move(Module), library.os());
			library.os().close();
            return true;
}

static llvm::Expected<std::unique_ptr<llvm::Module>>
cloneModuleToContext(const llvm::Module &Src,
                     llvm::LLVMContext &DstCtx) {
    // Serialize into an in-memory buffer.
    llvm::SmallVector<char, 0> Buffer;
    llvm::raw_svector_ostream OS(Buffer);

    llvm::WriteBitcodeToFile(Src, OS);

    // Deserialize using the destination context.
    llvm::MemoryBufferRef MB(
        llvm::StringRef(Buffer.data(), Buffer.size()),
        "module.bc"
    );

    return llvm::parseBitcodeFile(MB, DstCtx);
}

namespace mlir::rlc
{
#define GEN_PASS_DEF_RLCBACKENDPASS
#include "rlc/dialect/Passes.inc"

	struct RLCBackEndPass: impl::RLCBackEndPassBase<RLCBackEndPass>
	{
		using impl::RLCBackEndPassBase<RLCBackEndPass>::RLCBackEndPassBase;
		void runOnOperation()
		{
			LLVMContext LLVMcontext;
			auto Module = mlir::translateModuleToLLVMIR(
					getOperation(), LLVMcontext, getOperation().getName().value());
			assert(Module);
			Module->setTargetTriple(targetInfo->triple());

			std::string realOut = outputFile;
			if (realOut != "-")
				realOut = compileOnly ? outputFile : outputFile + ".o";

            llvm::SmallVector<error_code, 4> errors(jobs);
            llvm::SmallVector<std::unique_ptr<llvm::ToolOutputFile>, 4> libraries;
            for (auto i = 0; i != jobs; i++) {
                errors[i] = error_code();
                std::string fileName = i!= 0 ? realOut + llvm::Twine(i).str() + ".o" : realOut;
			    libraries.emplace_back(std::make_unique<llvm::ToolOutputFile>( 
					fileName, errors[i], llvm::sys::fs::OpenFlags::OF_None));
            }

            
            llvm::SmallVector<bool, 4>  success(jobs);
            if (jobs != 1) {
                llvm::SmallVector<std::function<void()>, 4> tasks(jobs, +[]{});
                size_t index = 0;
                llvm::SmallVector<std::unique_ptr<llvm::LLVMContext>,  4> ctxs;
                llvm::SmallVector<std::unique_ptr<llvm::Module>, 4> modules(jobs);
                
                llvm::SplitModule(*Module, jobs, [&](std::unique_ptr<llvm::Module> Part){
                    ctxs.emplace_back(std::make_unique<llvm::LLVMContext>());
                    modules[index] =  llvm::cantFail(cloneModuleToContext(*Part, *ctxs[index]));
                    tasks[index] = [&, index](){
                        success[index] = optimizeAndCompile(modules[index], *libraries[index], errors[index], targetInfo, emitSanitizer, emitFuzzer, dumpIR, OS, index);
                    };
                    index++;
                });
                llvm::ThreadPoolStrategy strategy;
                strategy.ThreadsRequested = jobs;
                strategy.Limit = true;
                llvm::DefaultThreadPool pool(strategy);
                for (size_t i = 0; i != libraries.size(); i++){
                    pool.async(tasks[i]);
                }
                pool.wait();
            } else {
                success[0] = optimizeAndCompile(Module, *libraries[0], errors[0], targetInfo, emitSanitizer, emitFuzzer, dumpIR, OS, 0);
            }

            
            for (size_t i = 0; i != libraries.size(); i++){
                if (!success[i]){
				    errs() << errors[i].message();
                    signalPassFailure();
                    return;
                }
            }

			if (dumpIR)
			{
                assert(jobs == 1);
				Module->print(*OS, nullptr);
                return;
			}


			if (compileOnly)
			{
                for (auto& library : libraries)
				    library->keep();
				return;
			}

			if (linkLibraries(
							libraries,
							clangPath,
							outputFile,
							targetInfo->isShared(),
							emitSanitizer,
							emitFuzzer,
							*extraObjectFiles,
							*rpaths,
							installName,
							*targetInfo,
							verbose) != 0)
				signalPassFailure();
		}
	};
}	 // namespace mlir::rlc
