#pragma once

#include "mlir/Pass/PassManager.h"
#include "rlc/backend/BackEnd.hpp"
#include "rlc/dialect/EntryPoint.hpp"

namespace mlir::rlc
{

	class Driver
	{
		public:
		enum class Request
		{
			printIncludedFiles,
			dumpUncheckedAST,
			dumpDot,
			dumpParsableGraph,
			dumpCheckedAST,
			dumpCWrapper,
			dumpNewCWrapper,
			dumpCSharp,
			dumpBeforeTemplate,
			dumpGodotWrapper,
			dumpPythonWrapper,
			dumpRubyWrapper,
			dumpJavaScriptWrapper,
			dumpTypeScriptDeclarations,
			dumpRLC,
			dumpAfterImplicit,
			dumpFlatIR,
			dumpMLIR,
			compile,
			executable,
			format,
			interpret
		};

		public:
		void configurePassManager(mlir::PassManager &manager) const;

		void setRequest(Request newRequest) { request = newRequest; }
		Request getRequest() const { return request; }
		void setHidePosition(bool doHide) { hidePosition = doHide; }
		void setEmitPreconditionChecks(bool doEmit)
		{
			emitPreconditionChecks = doEmit;
		}

		void setDumpIR(bool doDump) { dumpIR = doDump; }
		void setClangPath(std::string newPath) { clangPath = newPath; }
		void setAbortSymbol(std::string abortSym) { abortSymbol = abortSym; }
		void setExtraObjectFile(std::vector<std::string> newExtraObjectFiles)
		{
			extraObjectFiles = newExtraObjectFiles;
		}
		void setRPath(std::vector<std::string> newRPath) { rPath = newRPath; }

		void setEmitFuzzer(bool newEmitFuzzer) { emitFuzzer = newEmitFuzzer; }

		void setIncludeDirs(llvm::SmallVector<std::string, 4> newIncludeDirs)
		{
			includeDirs = newIncludeDirs;
		}

		void setTargetInfo(const TargetInfo *newTargetInfo)
		{
			targetInfo = newTargetInfo;
		}

		void setEmitBoundChecks(bool doEmit) { emitBoundChecks = doEmit; }
		void setEmitSanitizer(bool doEmit) { emitSanitizer = doEmit; }
		void setEmitDependencyFile(bool doEmit) { emitDependencyFile = doEmit; }

		void setSkipParsing(bool doIt = true) { skipParsing = doIt; }
		void setDebug(bool doIt = true) { debug = doIt; }
		void setVerbose(bool doIt = true) { verbose = doIt; }
		void setHideStandardLibFiles(bool doIt = true)
		{
			hideStandardLibFiles = doIt;
		}
		void setGraphInlineCalls(bool doIt) { graphInlineCalls = doIt; }
		void setKeepComments(bool doIt) { keepComments = doIt; }
		void setGraphKeepOnlyActions(bool doIt) { graphKeepOnlyActions = doIt; }
		void setWarnUnused(bool doIt) { warnUnused = doIt; }
		void setGraphRegexFilter(std::string s) { graphRegexFilter = s; }
		void setMutationInstrumentation(bool doIt)
		{
			mutationInstrumentation = doIt;
		}
		void setJobsCount(int jCount) { jobsCount = jCount; }
		// where the value returned by main is stored when the program is
		// interpreted
		void setInterpretExitCode(int64_t *code) { interpretExitCode = code; }
		void setInteractive(bool enabled) { interactive = enabled; }
		void setInterpretEntry(std::string entry)
		{
			interpretEntry = std::move(entry);
		}

		// the functions of the standard library that the program starts from, and
		// the action of the program that they are given
		void setEntryPoints(std::vector<EntryPoint> entries, std::string action)
		{
			entryPoints = std::move(entries);
			entryAction = std::move(action);
		}

		// what a fuzzer without an input does
		void setFuzzRun(int64_t seed, int64_t steps)
		{
			fuzzSeed = seed;
			fuzzSteps = steps;
		}

		// where the output of the interpreted function goes when the program is
		// compiled afterwards
		void setInterpretOutput(llvm::raw_ostream *stream)
		{
			interpretOutput = stream;
		}

		// names and patterns of the only functions that the compiled program
		// makes visible, separated by commas
		void setExportOnly(std::string names)
		{
			exportOnly = std::move(names);
			hidesFunctions = true;
		}

		// file name of the library that the python wrapper loads
		void setWrapperLibrary(std::string name)
		{
			wrapperLibrary = std::move(name);
		}

		Driver(
				llvm::SourceMgr &srcManager,
				llvm::ArrayRef<std::string> inputFile,
				std::string outputFile,
				llvm::raw_ostream &outputStream)
				: srcManager(&srcManager),
					inputFile(inputFile),
					outputFile(outputFile),
					OS(&outputStream)
		{
		}

		private:
		bool hidePosition = false;
		Request request = Request::executable;
		bool emitPreconditionChecks = true;
		bool emitBoundChecks = true;
		bool hideStandardLibFiles = true;
		bool emitFuzzer = false;
		bool emitSanitizer = false;
		bool emitDependencyFile = false;
		int jobsCount = 1;
		int64_t *interpretExitCode = nullptr;
		std::string interpretEntry = "main";
		bool interactive = false;
		std::vector<EntryPoint> entryPoints;
		std::string entryAction = "play";
		int64_t fuzzSeed = 1;
		int64_t fuzzSteps = 100;
		llvm::raw_ostream *interpretOutput = nullptr;
		std::string exportOnly = "";
		bool hidesFunctions = false;
		std::string wrapperLibrary = "";
		bool skipParsing = false;
		bool debug = false;
		bool keepComments = false;
		bool mutationInstrumentation = false;

		std::string clangPath = "clang";

		std::string abortSymbol = "";

		llvm::SourceMgr *srcManager;
		llvm::SmallVector<std::string, 2> inputFile;
		std::string outputFile;

		std::vector<std::string> extraObjectFiles = {};
		std::vector<std::string> rPath = {};
		llvm::SmallVector<std::string, 4> includeDirs = {};
		llvm::raw_ostream *OS;
		bool dumpIR = false;
		bool verbose = false;

		bool graphInlineCalls = false;
		bool warnUnused = false;
		bool graphKeepOnlyActions = false;
		std::string graphRegexFilter = ".*";

		const mlir::rlc::TargetInfo *targetInfo = nullptr;
	};
}	 // namespace mlir::rlc
