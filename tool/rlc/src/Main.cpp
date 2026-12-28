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
#include <optional>

#include "fstream"
#include "llvm/CodeGen/CommandFlags.h"
#include "llvm/InitializePasses.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Pass.h"
#include "llvm/PassRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Process.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/TargetParser/Host.h"
#include "mlir/Dialect/DLTI/DLTI.h"
#include "mlir/Dialect/Index/IR/IndexDialect.h"
#include "mlir/Dialect/MemRef/IR/MemRef.h"
#include "mlir/IR/BuiltinDialect.h"
#include "mlir/IR/Verifier.h"
#include "mlir/InitAllDialects.h"
#include "mlir/InitAllTranslations.h"
#include "mlir/Pass/Pass.h"
#include "mlir/Pass/PassManager.h"
#include "mlir/Target/LLVMIR/Dialect/Builtin/BuiltinToLLVMIRTranslation.h"
#include "mlir/Target/LLVMIR/Dialect/LLVMIR/LLVMToLLVMIRTranslation.h"
#include "mlir/Target/LLVMIR/Import.h"
#include "mlir/Target/LLVMIR/ModuleTranslation.h"
#include "mlir/Transforms/Passes.h"
#include "rlc/LibNames.hpp"
#include "rlc/backend/BackEnd.hpp"
#include "rlc/conversions/RLCToC.hpp"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Dialect.h"
#include "rlc/dialect/Passes.hpp"
#include "rlc/driver/Driver.hpp"
#include "rlc/parser/MultiFileParser.hpp"

#if NDEBUG
static constexpr const bool isDebug = false;
#else
static constexpr const bool isDebug = true;
#endif

using namespace rlc;
using namespace llvm;
using namespace std;

static llvm::codegen::RegisterCodeGenFlags Flags;
static cl::OptionCategory astDumperCategory("rlc options");
static cl::opt<string> InputFilePath(
		cl::Positional,
		cl::desc("<input-file>"),
		cl::init("-"),
		cl::cat(astDumperCategory));

static cl::list<std::string> ExtraObjectFiles(
		cl::Positional, cl::desc("<extra-object-files>"));
static cl::list<std::string> IncludeDirs("i", cl::desc("<include dirs>"));

static cl::opt<bool> dumpTokens(
		"token",
		cl::desc("dumps the tokens and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> instrumentMutation(
		"mutation-testing",
		cl::desc("introduce mutations"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpDot(
		"dot",
		cl::desc("dump dot of actions"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<std::string> graphRegexFilter(
		"graph-filter",
		cl::desc("filter the dot dump by the name of the action function"),
		cl::init(".*"),
		cl::cat(astDumperCategory));

static cl::opt<bool> graphKeepOnlyActions(
		"graph-only-actions",
		cl::desc("remove from the graph non actions"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> graphInlineCalls(
		"graph-inline",
		cl::desc("inline calls graph"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpParsableGraph(
		"graph",
		cl::desc("dump machine parsable graph"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpUncheckedAST(
		"unchecked",
		cl::desc("dumps the unchcked ast and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpFlatIR(
		"flattened",
		cl::desc("dump ir before lowering to llvm dialect"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> profileMemory(
		"profile-memory",
		cl::desc("mesure memory usage"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> timing(
		"timing",
		cl::desc("mesure time"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpCheckedAST(
		"type-checked",
		cl::desc("dumps the type checked ast before template expansion and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dropComments(
		"drop-comments",
		cl::desc("drop comments from the ir"),
		cl::init(true),
		cl::cat(astDumperCategory));

static cl::opt<bool> compileOnly(
		"compile",
		cl::desc("compile but do not link"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<std::string> clangPath(
		"clang",
		cl::desc("Clang executable used to locate linker tools and sanitizer runtimes"),
		cl::init("clang"),
		cl::cat(astDumperCategory));

static cl::opt<std::string> abortSymbol(
		"abort-symbol",
		cl::desc("abort symbol called by assertions"),
		cl::init(""),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpGodotWrapper(
		"godot",
		cl::desc("dumps the godot wrapper and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> printIROnFailure(
		"print-ir-on-failure",
		cl::desc("prints ir on failure"),
		cl::init(isDebug),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpBeforeTemplate(
		"before-template",
		cl::desc("dumps ir before template expansion"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpCWrapper(
		"header",
		cl::desc("dumps the c wrapper and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpNewCWrapper(
		"new-header",
		cl::desc("dumps the new c wrapper and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpCSharpWrapper(
		"c-sharp",
		cl::desc("dumps the c sharp wrapper and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpRubyWrapper(
		"ruby",
		cl::desc("emits the ruby wrapper and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpJavaScriptWrapper(
		"javascript",
		cl::desc("emits the JavaScript wrapper of the program compiled to "
						 "WebAssembly and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpTypeScriptDeclarations(
		"typescript",
		cl::desc("emits the TypeScript declarations of the JavaScript wrapper "
						 "and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpPythonWrapper(
		"python",
		cl::desc("dumps the ast of python and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<std::string> wrapperLibrary(
		"wrapper-library",
		cl::desc("file name of the library that the python wrapper loads from its "
						 "own directory, lib.so by default"),
		cl::init(""),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpAfterImplicit(
		"after-implicit",
		cl::desc("dumps the ast after implicit function expansions and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpRLC(
		"rlc",
		cl::desc("dumps the ast and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> hidePosition(
		"hide-position",
		cl::desc("does not print source file position in ast"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<int> jobs(
		"jobs",
		cl::desc("number of jobs"),
		cl::init(1),
		cl::cat(astDumperCategory));

static cl::alias v2("j", cl::aliasopt(jobs));

static cl::opt<bool> hideDataLayout(
		"hide-dl",
		cl::desc("does not the datalayout of the file"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> debugInfo(
		"g",
		cl::desc("Add debug info to the output"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> hideStandardLibFiles(
		"hide-standard-lib-files",
		cl::desc(
				"When using --print-included-files , hide the ones from the "
				"standard library"),
		cl::init(true),
		cl::cat(astDumperCategory));

static cl::opt<bool> warnUnused(
		"warn-unused",
		cl::desc("Emit a warning when a global object exists but has no users"),
		cl::init(true),
		cl::cat(astDumperCategory));

static cl::opt<bool> printIncludedFiles(
		"print-included-files",
		cl::desc(
				"Instead of compiling, print the content of every file included "
				"by the compilation process"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> dumpMLIR(
		"mlir",
		cl::desc("dumps the mlir and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> shared(
		"shared",
		cl::desc("compile as shared lib"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> verbose(
		"verbose",
		cl::desc("compile as shared lib"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::alias v1("v", cl::aliasopt(verbose));

static cl::opt<bool> dumpIR(
		"ir",
		cl::desc("dumps the llvm-ir and exits"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<string> outputFile(
		"o", cl::desc("<output-file>"), cl::init("-"), cl::cat(astDumperCategory));

static cl::opt<bool> emitPreconditionChecks(
		"emit-precondition-checks",
		cl::desc("emits precondition checks for functions"),
		cl::init(true),
		cl::cat(astDumperCategory));

static cl::opt<bool> emitBoundChecks(
		"emit-bound-checks",
		cl::desc("emit bound checks for array accesses"),
		cl::init(true),
		cl::cat(astDumperCategory));

static cl::opt<bool> Optimize(
		"O2",
		cl::desc("Optimize"),
		cl::callback([](const bool &value) {
			emitPreconditionChecks.setInitialValue(!value);
			emitBoundChecks.setInitialValue(!value);
		}),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> ExpectFail(
		"expect-fail",
		cl::desc("return error code 0 on failure and error code 1 on success"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<std::string> customTargetTriple(
		"target",
		cl::desc(
				"specify a target triple, if empty the default target triple will "
				"be used instead"),
		cl::init(""),
		cl::cat(astDumperCategory));

static cl::opt<std::string> customFuzzerLibPath(
		"fuzzer-lib",
		cl::desc("path to the fuzzer library."),
		cl::init(""),
		cl::cat(astDumperCategory));

static cl::opt<bool> formatFile(
		"format",
		cl::desc("print the file formatted"),
		cl::init(false),
		cl::cat(astDumperCategory),
		cl::callback([](const bool &value) {
			dropComments.setInitialValue(!value);
		}));

static cl::opt<std::string> interact(
		"interact",
		cl::desc("run a parameterless action and read one action call per line"),
		cl::value_desc("action"),
		cl::cat(astDumperCategory));

static cl::opt<std::string> interpretProgram(
		"interpret",
		cl::desc(
				"run the main function of the program with the interpreter instead "
				"of compiling it, the exit code is the value main returns. "
				"--interpret=name runs the function name instead, and when it "
				"returns a String writes the string to the output"),
		cl::ValueOptional,
		cl::init(""),
		cl::value_desc("function"),
		cl::cat(astDumperCategory));

static cl::opt<std::string> interpretOutput(
		"interpret-output",
		cl::desc(
				"with --interpret=name, write what the function prints and returns "
				"to a file, then compile the program without that function"),
		cl::init(""),
		cl::value_desc("file"),
		cl::cat(astDumperCategory));

static cl::opt<std::string> exportOnly(
		"export-only",
		cl::desc("make visible outside of the compiled program only the functions "
						 "with these names, separated by commas, in which * stands for any "
						 "text. The program can add names with export_always while it is "
						 "interpreted"),
		cl::value_desc("names"),
		cl::cat(astDumperCategory));

static cl::opt<bool> safeInterpreter(
		"safe",
		cl::desc(
				"with --interpret, stop the program when it tries to use anything but "
				"memory and its output, such as files"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<std::string> entryAction(
		"action",
		cl::desc("the action of the program that --fuzzer, --entry and the "
						 "functions of the standard library run by --interpret start"),
		cl::init("play"),
		cl::value_desc("name"),
		cl::cat(astDumperCategory));

static cl::list<std::string> entries(
		"entry",
		cl::desc("add a function of the standard library to the program, by the "
						 "name of its file in the folder entry, such as learn"),
		cl::CommaSeparated,
		cl::value_desc("name"),
		cl::cat(astDumperCategory));

static cl::opt<std::string> fuzzMode(
		"fuzz-mode",
		cl::desc("how --fuzzer and --interpret=fuzz choose what to do: legal picks "
						 "one of the legal actions, bytes reads any action, and ui clicks "
						 "on the interface. A file entry/fuzz_NAME.rl adds the mode NAME"),
		cl::init("legal"),
		cl::value_desc("name"),
		cl::cat(astDumperCategory));

static cl::opt<mlir::rlc::FuzzPrint> fuzzPrint(
		"fuzz-print",
		cl::desc("what a fuzzer prints of each step. --interpret=fuzz prints the "
						 "clicks with --fuzz-mode=ui and otherwise the actions, and "
						 "--fuzzer prints nothing, unless this is given"),
		cl::values(
				clEnumValN(
						mlir::rlc::FuzzPrint::actions, "actions", "the actions it plays"),
				clEnumValN(
						mlir::rlc::FuzzPrint::clicks,
						"clicks",
						"what it clicks, as commands of play_ui"),
				clEnumValN(
						mlir::rlc::FuzzPrint::nothing, "nothing", "only what is wrong")),
		cl::init(mlir::rlc::FuzzPrint::nothing),
		cl::cat(astDumperCategory));

static cl::opt<int64_t> fuzzSeed(
		"fuzz-seed",
		cl::desc("the seed of --interpret=fuzz"),
		cl::init(1),
		cl::cat(astDumperCategory));

static cl::opt<int64_t> fuzzSteps(
		"fuzz-steps",
		cl::desc("how many actions --interpret=fuzz plays"),
		cl::init(100),
		cl::cat(astDumperCategory));

// the value returned by main when the program is interpreted
static int64_t interpretExitCode = 0;

static cl::opt<bool> generateDependecyFile(
		"MD",
		cl::desc("creates a dependency file called OUTPUT.dep"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<std::string> customRuntime(
		"runtime-lib",
		cl::desc("path to runtime"),
		cl::init(""),
		cl::cat(astDumperCategory));

static cl::opt<bool> sanitize(
		"sanitize",
		cl::desc("emit the sanitizer instrumentation"),
		cl::init(false),
		cl::cat(astDumperCategory));

static cl::opt<bool> pylib(
		"pylib",
		cl::desc("link against python interpreter"),
		cl::init(false),
		cl::cat(astDumperCategory),
		cl::callback([](const bool &value) {
			abortSymbol.setInitialValue("rl_py_abort");
		}));

static cl::opt<std::string> customPythonLibPath(
		"pyrlc-lib",
		cl::desc("path to the pyrlc library."),
		cl::init(""),
		cl::cat(astDumperCategory),
		cl::callback([](const std::string &value) {
			pylib.setInitialValue(true);
		}));

static cl::opt<bool> emitFuzzer(
		"fuzzer",
		cl::desc("emit a fuzzer of the action given by --action. It calls the "
						 "function fuzz(Vector<Byte>) of the program, or the one of "
						 "--fuzz-mode when there is none"),
		cl::init(false),
		cl::cat(astDumperCategory),
		cl::callback([](const bool &value) {
			abortSymbol.setInitialValue("abort");
		}),
		cl::callback([](const bool &value) { sanitize.setInitialValue(value); }));

cl::list<std::string> RPath("rpath", cl::desc("<rpath>"));

int main(int argc, char *argv[]);

static mlir::rlc::Driver::Request getRequest()
{
	using namespace mlir::rlc;
	if (dumpUncheckedAST)
		return Driver::Request::dumpUncheckedAST;
	if (dumpDot)
		return Driver::Request::dumpDot;
	if (dumpParsableGraph)
		return Driver::Request::dumpParsableGraph;
	if (dumpCheckedAST)
		return Driver::Request::dumpCheckedAST;
	if (dumpCWrapper)
		return Driver::Request::dumpCWrapper;
	if (dumpNewCWrapper)
		return Driver::Request::dumpNewCWrapper;
	if (dumpCSharpWrapper)
		return Driver::Request::dumpCSharp;
	if (dumpGodotWrapper)
		return Driver::Request::dumpGodotWrapper;
	if (dumpPythonWrapper)
		return Driver::Request::dumpPythonWrapper;
	if (dumpRubyWrapper)
		return Driver::Request::dumpRubyWrapper;
	if (dumpJavaScriptWrapper)
		return Driver::Request::dumpJavaScriptWrapper;
	if (dumpTypeScriptDeclarations)
		return Driver::Request::dumpTypeScriptDeclarations;
	if (dumpRLC)
		return Driver::Request::dumpRLC;
	if (dumpAfterImplicit)
		return Driver::Request::dumpAfterImplicit;
	if (dumpFlatIR)
		return Driver::Request::dumpFlatIR;
	if (dumpMLIR)
		return Driver::Request::dumpMLIR;
	if (compileOnly)
		return Driver::Request::compile;
	if (dumpBeforeTemplate)
		return Driver::Request::dumpBeforeTemplate;
	if (formatFile)
		return Driver::Request::format;
	if (printIncludedFiles)
		return Driver::Request::printIncludedFiles;
	if (not interact.empty() or
			(interpretProgram.getNumOccurrences() != 0 and interpretOutput.empty()))
		return Driver::Request::interpret;
	return Driver::Request::executable;
}

// The functions of the standard library that the command line asks for.
static std::vector<mlir::rlc::EntryPoint> getEntryPoints()
{
	std::vector<mlir::rlc::EntryPoint> result;
	using mlir::rlc::FuzzPrint;
	const bool modeGiven = fuzzMode.getNumOccurrences() != 0;
	const bool printGiven = fuzzPrint.getNumOccurrences() != 0;
	if (emitFuzzer)
		result.push_back({ "fuzz", "fuzz_" + fuzzMode, true, modeGiven, fuzzPrint });
	if (interpretProgram == "fuzz")
	{
		FuzzPrint print = fuzzPrint;
		if (not printGiven)
			print = fuzzMode == "ui" ? FuzzPrint::clicks : FuzzPrint::actions;
		result.push_back({ "fuzz", "fuzz_" + fuzzMode, false, modeGiven, print });
	}
	else if (not interpretProgram.empty())
		result.push_back({ interpretProgram, interpretProgram, false, false });
	for (const auto &name : entries)
		result.push_back({ name, name, false, true });
	return result;
}

static std::string toNative(llvm::StringRef path)
{
	SmallVector<char> converted;
	llvm::sys::path::native(Twine(path), converted);
	std::string out(converted.begin(), converted.end());
	return out;
}

static mlir::rlc::Driver configureDriver(
		char *argv[],
		llvm::SourceMgr &srcManager,
		llvm::raw_ostream &OS,
		mlir::rlc::TargetInfo &info)
{
	using namespace mlir::rlc;
	llvm::SmallVector<std::string, 4> inputs = { InputFilePath };
	std::vector<std::string> objectFiles;
	for (auto &file : ExtraObjectFiles)
	{
		if (llvm::StringRef(file).ends_with(".rl"))
			inputs.push_back(file);
		else
			objectFiles.push_back(file);
	}

	auto pathToRlc = llvm::sys::fs::getMainExecutable(argv[0], (void *) &main);
	auto rlcDirectory =
			llvm::sys::path::parent_path(pathToRlc).str() + "/../lib/rlc/stdlib";
	rlcDirectory = toNative(rlcDirectory);
	llvm::SmallVector<std::string, 4> includes(
			IncludeDirs.begin(), IncludeDirs.end());
	for (auto &file : inputs)
	{
		auto directory = llvm::sys::path::parent_path(file);
		includes.push_back(directory.str());
	}
	includes.push_back(rlcDirectory);

	if (pylib)
	{
		auto envVal = llvm::sys::Process::GetEnv("RLC_PYTHON_LIB_PATH");
		if (envVal.has_value() and customPythonLibPath.empty())
			customPythonLibPath = *envVal;

		string pyrlcLibPath = customPythonLibPath.empty()
															? llvm::sys::path::parent_path(pathToRlc).str() +
																		"/../lib/" + PYRLC_LIBRARY_FILENAME
															: customPythonLibPath.getValue();
		pyrlcLibPath = toNative(pyrlcLibPath);

		objectFiles.push_back(pyrlcLibPath);
		RPath.addValue(llvm::sys::path::parent_path(pyrlcLibPath).str());
	}

	if (emitFuzzer)
	{
		string fuzzerLibPath = customFuzzerLibPath.empty()
															 ? llvm::sys::path::parent_path(pathToRlc).str() +
																		 "/../lib/" + FUZZER_LIBRARY_FILENAME
															 : customFuzzerLibPath.getValue();
		fuzzerLibPath = toNative(fuzzerLibPath);

		objectFiles.push_back(fuzzerLibPath);
		RPath.addValue(llvm::sys::path::parent_path(fuzzerLibPath).str());
	}

	string runtimeLibPath = customRuntime;
	auto envVal = llvm::sys::Process::GetEnv("RLC_RUNTIME_LIB_PATH");
	if (runtimeLibPath.empty())
	{
		if (envVal.has_value())
			runtimeLibPath = toNative(*envVal);
		else
			runtimeLibPath = toNative(
					llvm::sys::path::parent_path(pathToRlc).str() + "/../lib/" +
					RUNTIME_LIBRARY_FILENAME);
	}

	if (not emitFuzzer)
		objectFiles.push_back(runtimeLibPath);

	Driver driver(srcManager, inputs, outputFile, OS);
	driver.setRequest(getRequest());
	driver.setDebug(debugInfo);
	driver.setWarnUnused(warnUnused);
	driver.setEmitDependencyFile(generateDependecyFile);
	driver.setHidePosition(hidePosition);
	driver.setEmitPreconditionChecks(emitPreconditionChecks);
	driver.setDumpIR(dumpIR);
	driver.setClangPath(clangPath);
	driver.setIncludeDirs(includes);
	driver.setExtraObjectFile(objectFiles);
	driver.setRPath(RPath);
	driver.setEmitFuzzer(emitFuzzer);
	driver.setEmitSanitizer(sanitize);
	driver.setTargetInfo(&info);
	driver.setKeepComments(!dropComments);
	driver.setEmitBoundChecks(emitBoundChecks);
	driver.setVerbose(verbose);
	driver.setJobsCount(jobs);
	driver.setAbortSymbol(abortSymbol);
	driver.setHideStandardLibFiles(hideStandardLibFiles);
	driver.setGraphInlineCalls(graphInlineCalls);
	driver.setGraphKeepOnlyActions(graphKeepOnlyActions);
	driver.setGraphRegexFilter(graphRegexFilter);
	driver.setMutationInstrumentation(instrumentMutation);
	driver.setInterpretExitCode(&interpretExitCode);
	driver.setWrapperLibrary(wrapperLibrary);
	if (not interact.empty())
	{
		driver.setInteractive(true);
		driver.setInterpretEntry(interact);
	}
	if (not interpretProgram.empty())
		driver.setInterpretEntry(interpretProgram);
	driver.setEntryPoints(getEntryPoints(), entryAction);
	driver.setFuzzRun(fuzzSeed, fuzzSteps);
	if (exportOnly.getNumOccurrences() != 0)
		driver.setExportOnly(exportOnly);

	return driver;
}

static size_t getRSSKiB()
{
	std::ifstream file("/proc/self/status");
	std::string key;

	while (file >> key)
	{
		if (key == "VmRSS:")
		{
			size_t value;
			file >> value;
			return value;
		}
		std::string rest;
		std::getline(file, rest);
	}
	return 0;
}

struct MemoryInstrumentation: mlir::PassInstrumentation
{
	void runBeforePass(mlir::Pass *pass, mlir::Operation *op) override
	{
		llvm::errs() << "BEFORE " << pass->getName()
								 << " RSS=" << getRSSKiB() / 1024 << " MiB\n";
	}

	void runAfterPass(mlir::Pass *pass, mlir::Operation *op) override
	{
		llvm::errs() << "AFTER  " << pass->getName()
								 << " RSS=" << getRSSKiB() / 1024 << " MiB\n";
	}
};

static int run(
		mlir::MLIRContext &context,
		const mlir::rlc::Driver &driver,
		const std::string &inputFile,
		const mlir::rlc::TargetInfo &info,
		bool printIR)
{
	mlir::PassManager manager(&context);
	manager.enableVerifier(isDebug and not formatFile);
	driver.configurePassManager(manager);

	if (timing)
		manager.enableTiming();

	if (profileMemory)
		manager.addInstrumentation(std::make_unique<MemoryInstrumentation>());

	auto ast = mlir::ModuleOp::create(
			mlir::FileLineColLoc::get(&context, inputFile, 0, 0), inputFile);

	if (not hideDataLayout)
	{
		auto mlirDl = mlir::translateDataLayout(info.getDataLayout(0), &context);
		ast->setAttr("rlc.target_datalayout", mlirDl);
	}

	if (safeInterpreter)
		ast->setAttr(
				mlir::rlc::safeProgramAttrName, mlir::UnitAttr::get(&context));

	if (manager.run(ast).failed())
	{
		if (printIR)
		{
			mlir::OpPrintingFlags flags;
			if (not hidePosition)
				flags.enableDebugInfo(true);
			ast.print(llvm::errs(), flags);
		}
		return -1;
	}
	if (driver.getRequest() == mlir::rlc::Driver::Request::interpret)
		return static_cast<int>(interpretExitCode);
	return 0;
}

static int errorCode(int error_code)
{
	if (ExpectFail and error_code != 0)
		return 0;
	if (ExpectFail and error_code == 0)
		return -1;
	return error_code;
}

int main(int argc, char *argv[])
{
	llvm::cl::HideUnrelatedOptions(astDumperCategory);
	cl::ParseCommandLineOptions(argc, argv);
	InitLLVM X(argc, argv);
	mlir::rlc::initLLVM();
	mlir::registerAllTranslations();

	mlir::MLIRContext context(mlir::MLIRContext::Threading::DISABLED);
	llvm::SourceMgr sourceManager;
	mlir::SourceMgrDiagnosticHandler diagnostic(
			sourceManager, &context, [](mlir::Location) { return true; });
	mlir::registerBuiltinDialectTranslation(context);
	mlir::DialectRegistry Registry;
	Registry.insert<
			mlir::BuiltinDialect,
			mlir::memref::MemRefDialect,
			mlir::rlc::RLCDialect,
			mlir::DLTIDialect,
			mlir::index::IndexDialect>();
	std::string targetTriple = llvm::sys::getDefaultTargetTriple();
	// the JavaScript wrapper describes the memory of the WebAssembly module
	if (dumpJavaScriptWrapper or dumpTypeScriptDeclarations)
		targetTriple = "wasm32-unknown-emscripten";
	if (customTargetTriple != "")
		targetTriple = customTargetTriple;
	mlir::rlc::TargetInfo targetInfo(targetTriple, shared, Optimize, jobs);

	mlir::registerLLVMDialectTranslation(Registry);
	context.appendDialectRegistry(Registry);
	context.loadAllAvailableDialects();

	if (interact.getNumOccurrences() and
			(interact.empty() or interpretProgram.getNumOccurrences() or
			 not interpretOutput.empty()))
	{
		errs() << "--interact needs an action name and cannot be combined with --interpret or --interpret-output\n";
		return errorCode(-1);
	}
	if (safeInterpreter and interpretProgram.getNumOccurrences() == 0 and
			interact.empty())
	{
		errs() << "--safe needs --interpret\n";
		return errorCode(-1);
	}
	if ((fuzzMode.getNumOccurrences() != 0 or
			 fuzzPrint.getNumOccurrences() != 0) and
			not emitFuzzer and interpretProgram != "fuzz")
	{
		errs() << "--fuzz-mode and --fuzz-print need --fuzzer or "
							"--interpret=fuzz\n";
		return errorCode(-1);
	}
	if (fuzzPrint == mlir::rlc::FuzzPrint::clicks and
			(fuzzMode == "legal" or fuzzMode == "bytes"))
	{
		errs() << "--fuzz-print=clicks needs --fuzz-mode=ui\n";
		return errorCode(-1);
	}
	if (not interpretOutput.empty() and
			(interpretProgram.empty() or interpretOutput == outputFile))
	{
		errs() << "--interpret-output needs --interpret=name, and a file other "
							"than that of -o\n";
		return errorCode(-1);
	}

	// The linker adds these extensions. Do it first, or the stream opened below
	// leaves an empty file with the name that was given.
	if (outputFile != "-" and targetInfo.isWindows() and not dumpIR and
			not dumpTokens and
			getRequest() == mlir::rlc::Driver::Request::executable)
	{
		llvm::StringRef extension = shared ? ".dll" : ".exe";
		if (not llvm::StringRef(outputFile).ends_with(extension))
			outputFile = (llvm::StringRef(outputFile) + extension).str();
	}

	if (outputFile == "-" and
			(getRequest() == mlir::rlc::Driver::Request::executable or
			 getRequest() == mlir::rlc::Driver::Request::compile) and
			not dumpIR and not dumpTokens)
	{
		errs()
				<< "cannot write on a executable on stdout, specify a path with -o\n";
		return errorCode(-1);
	}
	else
	{
		llvm::sys::fs::remove(outputFile);
	}

	error_code error;
	raw_fd_ostream OS(outputFile, error);
	if (error)
	{
		errs() << error.message();
		return errorCode(-1);
	}

	if (dumpTokens)
	{
		std::string fullPath;
		sourceManager.AddIncludeFile(InputFilePath, SMLoc(), fullPath);
		Lexer lexer(sourceManager.getMemoryBuffer(1)->getBuffer().data());
		lexer.print(OS);
		return errorCode(0);
	}

	std::optional<raw_fd_ostream> interpreted;
	if (not interpretOutput.empty())
	{
		interpreted.emplace(interpretOutput, error);
		if (error)
		{
			errs() << interpretOutput << ": " << error.message() << "\n";
			return errorCode(-1);
		}
	}

	auto driver = configureDriver(argv, sourceManager, OS, targetInfo);
	if (interpreted)
		driver.setInterpretOutput(&*interpreted);
	// lld, which links in this process on windows, resets every command line
	// option, including those of rlc. Copy the ones that are read after it.
	const std::string writtenFile = outputFile;
	const bool expectFail = ExpectFail;
	const bool printIR = printIROnFailure;
	int result = run(context, driver, InputFilePath, targetInfo, printIR);
	ExpectFail = expectFail;
	// The stream above creates the output even if linking never starts.
	// Keep textual diagnostics and interpreter output on nonzero exits.
	if (result != 0 and !dumpIR and
			(driver.getRequest() == mlir::rlc::Driver::Request::executable or
			 driver.getRequest() == mlir::rlc::Driver::Request::compile))
	{
		OS.close();
		if (auto error = llvm::sys::fs::remove(writtenFile))
			errs() << "could not remove " << writtenFile << ": " << error.message()
						 << "\n";
	}
	return errorCode(result);
}
