#include "rlc/driver/Driver.hpp"

#include "mlir/Dialect/LLVMIR/LLVMDialect.h"
#include "mlir/Dialect/LLVMIR/Transforms/Passes.h"
#include "mlir/Pass/PassManager.h"
#include "mlir/Transforms/Passes.h"
#include "rlc/dialect/Dialect.h"
#include "rlc/dialect/Passes.hpp"

namespace mlir::rlc
{

	void Driver::configurePassManager(mlir::PassManager &manager) const
	{
		if (not skipParsing)
		{
			manager.addPass(
					mlir::rlc::createParseFilePass(
							{ &includeDirs,
								inputFile,
								srcManager,
								keepComments,
								emitDependencyFile ? outputFile : "",
								entryPoints }));
		}
		if (request == Request::printIncludedFiles)
		{
			manager.addPass(
					mlir::rlc::createPrintIncludedFilesPass(
							{ &includeDirs, inputFile, srcManager, OS }));
			return;
		}
		if (request == Request::dumpUncheckedAST)
		{
			manager.addPass(mlir::rlc::createPrintIRPass({ OS, hidePosition }));
			return;
		}

		manager.addPass(mlir::rlc::createEmitEnumEntitiesPass());
		manager.addPass(mlir::rlc::createMemberFunctionsToRegularFunctionsPass());
		manager.addPass(mlir::rlc::createTypeCheckEntitiesPass());
		manager.addPass(mlir::rlc::createTypeCheckPass());
		if (not entryPoints.empty() and request != Request::format)
			manager.addPass(mlir::rlc::createEmitEntryPointsPass(
					{ entryPoints, entryAction }));
		if (warnUnused)
			manager.addPass(mlir::rlc::createWarnUnusedPass({ interpretEntry }));
		if (request == Request::dumpDot or request == Request::dumpParsableGraph)
		{
			manager.addPass(
					mlir::rlc::createUncheckedAstToDotPass(
							{ OS,
								request == Request::dumpParsableGraph,
								graphInlineCalls,
								graphKeepOnlyActions,
								graphRegexFilter }));
			return;
		}

		if (request == Request::format)
		{
			manager.addPass(
					mlir::rlc::createSerializeRLPass(
							{ OS, llvm::StringRef(inputFile.front()) }));
			return;
		}
		manager.addPass(mlir::rlc::createLowerFormatStringsPass());
		if (request == Request::interpret)
		{
			manager.addPass(mlir::rlc::createInterpretPass(
					{ OS, interpretExitCode, interpretEntry, false, interactive }));
			return;
		}
		if (interpretOutput != nullptr)
			manager.addPass(mlir::rlc::createInterpretPass(
					{ interpretOutput, interpretExitCode, interpretEntry, true }));
		manager.addPass(mlir::rlc::createStripCompileTimeFunctionsPass());

		if (mutationInstrumentation)
		{
			manager.addPass(mlir::rlc::createMutationTestInstrumentationPass());
		}
		manager.addPass(mlir::rlc::createLowerSubActionStatements());
		manager.addPass(mlir::rlc::createValidateStorageQualifiersPass());

		if (request == Request::dumpCheckedAST)
		{
			manager.addPass(mlir::rlc::createPrintIRPass({ OS, hidePosition }));
			return;
		}
		manager.addPass(mlir::createCanonicalizerPass());
		manager.addPass(mlir::rlc::createLowerForLoopsPass());
		manager.addPass(mlir::rlc::createLowerInitializerListsPass());

		manager.addPass(mlir::rlc::createEmitImplicitDestructorInvocationsPass());
		manager.addPass(mlir::rlc::createEmitImplicitDestructorsPass());
		manager.addPass(mlir::rlc::createLowerForFieldOpPass());
		manager.addPass(mlir::rlc::createLowerIsOperationsPass());
		manager.addPass(mlir::rlc::createLowerAssignPass());
		manager.addPass(mlir::rlc::createLowerConstructOpPass());
		manager.addPass(mlir::rlc::createLowerDestructorsPass());

		if (request == Request::dumpBeforeTemplate)
		{
			manager.addPass(mlir::rlc::createPrintIRPass({ OS, hidePosition }));
			return;
		}
		manager.addPass(mlir::rlc::createInstantiateTemplatesPass());
		manager.addPass(mlir::rlc::createLowerValueLiteralUsesPass());
		manager.addPass(mlir::rlc::createStripCompileTimeFunctionsPass(
				{ /*after_templates=*/true }));

		manager.addPass(mlir::rlc::createLowerConstructOpPass());
		manager.addPass(mlir::rlc::createLowerAssignPass());
		manager.addPass(mlir::rlc::createEmitImplicitDestructorsPass());
		manager.addPass(mlir::rlc::createLowerDestructorsPass());

		manager.addPass(mlir::rlc::createEmitImplicitAssignPass());
		manager.addPass(mlir::rlc::createEmitImplicitInitPass());
		manager.addPass(mlir::rlc::createLowerArrayCallsPass());

		if (request == Request::dumpCWrapper)
		{
			manager.addPass(mlir::rlc::createPrintCHeaderPass({ OS }));
			return;
		}

		if (request == Request::dumpNewCWrapper)
		{
			manager.addPass(mlir::rlc::createPrintNewCHeaderPass({ OS }));
			return;
		}

		if (request == Request::dumpCSharp)
		{
			manager.addPass(
					mlir::rlc::createPrintCSharpPass(
							{ OS, targetInfo->isMacOS(), targetInfo->isWindows() }));
			return;
		}

		if (request == Request::dumpGodotWrapper)
		{
			manager.addPass(mlir::rlc::createPrintGodotPass({ OS }));
			return;
		}

		if (request == Request::dumpRubyWrapper)
		{
			manager.addPass(mlir::rlc::createSortTypeDeclarationsPass());
			manager.addPass(
					mlir::rlc::createPrintRubyPass(
							{ OS, targetInfo->isMacOS(), targetInfo->isWindows() }));
			return;
		}

		if (request == Request::dumpJavaScriptWrapper or
				request == Request::dumpTypeScriptDeclarations)
		{
			manager.addPass(mlir::rlc::createSortTypeDeclarationsPass());
			manager.addPass(
					mlir::rlc::createPrintJavaScriptPass(
							{ OS, request == Request::dumpTypeScriptDeclarations }));
			return;
		}

		if (request == Request::dumpPythonWrapper)
		{
			manager.addPass(mlir::rlc::createSortTypeDeclarationsPass());
			manager.addPass(
					mlir::rlc::createPrintPythonPass({ OS,
																						 targetInfo->isMacOS(),
																						 targetInfo->isWindows(),
																						 wrapperLibrary }));
			return;
		}

		if (request == Request::dumpRLC)
		{
			manager.addPass(mlir::rlc::createPrintIRPass({ OS, hidePosition }));
			return;
		}

		manager.addPass(mlir::rlc::createLowerActionPass());
		manager.addPass(mlir::rlc::createLowerAssignPass());

		// Action lowering materializes array accesses for subaction receivers.
		// Instrument those accesses as well as the original expressions.
		if (emitBoundChecks)
			manager.addPass(mlir::rlc::createAddOutOfBoundsCheckPass());

		if (request == Request::dumpAfterImplicit)
		{
			manager.addPass(mlir::rlc::createPrintIRPass({ OS, hidePosition }));
			return;
		}

		manager.addPass(mlir::rlc::createExtractPreconditionPass());

		if (emitPreconditionChecks)
		{
			manager.addPass(mlir::rlc::createAddPreconditionsCheckPass());
		}

		manager.addPass(mlir::rlc::createLowerAssertsPass());

		manager.addPass(mlir::rlc::createConstantArrayToGlobalPass());

		manager.addPass(mlir::rlc::createLowerToCfPass());
		manager.addPass(mlir::rlc::createActionStatementsToCoroPass());
		manager.addPass(mlir::rlc::createStripFunctionMetadataPass());
		if (hidesFunctions)
			manager.addPass(mlir::rlc::createHideFunctionsPass(
					{ exportOnly, request == Request::executable }));
		manager.addPass(mlir::rlc::createRewriteCallSignaturesPass());
		manager.addPass(mlir::rlc::createRemoveUninitConstructsPass());
		if (request == Request::dumpFlatIR)
		{
			manager.addPass(mlir::rlc::createPrintIRPass({ OS, hidePosition }));
			return;
		}
		manager.addPass(mlir::rlc::createLowerToLLVMPass({ debug, abortSymbol }));
		manager.addPass(mlir::rlc::createRemoveUselessAllocaPass());
		if (request == Request::executable and not emitFuzzer)
			manager.addPass(mlir::rlc::createEmitMainPass({ debug }));
		manager.addPass(mlir::createCanonicalizerPass());
		manager.addPass(mlir::rlc::createHoistAllocaPass());

		if (request == Request::dumpMLIR)
		{
			manager.addPass(mlir::rlc::createPrintIRPass({ OS, hidePosition }));
			return;
		}
		if (debug)
			manager.addPass(mlir::LLVM::createDIScopeForLLVMFuncOpPass());
		manager.addPass(
				mlir::rlc::createRLCBackEndPass(
						mlir::rlc::RLCBackEndPassOptions{ OS,
																							clangPath,
																							outputFile,
																							&extraObjectFiles,
																							dumpIR,
																							Request::compile == request,
																							emitSanitizer,
																							emitFuzzer,
																							&rPath,
																							installName,
																							targetInfo,
																							verbose,
																							jobsCount }));
	}

}	 // namespace mlir::rlc
