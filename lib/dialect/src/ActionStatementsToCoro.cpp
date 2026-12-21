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
#include "llvm/ADT/TypeSwitch.h"
#include "mlir/IR/BuiltinDialect.h"
#include "mlir/IR/IRMapping.h"
#include "mlir/IR/Verifier.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
#include "ActionResumptions.hpp"
#include "rlc/dialect/conversion/TypeConverter.h"

// insert a store of -1 to the resumption index after every yield and every
// return
static void insertTerminatorResumptionIndexStore(
		mlir::rlc::FlatFunctionOp fun,
		mlir::IRRewriter& rewriter,
		mlir::Value resumeIndex)
{
	llvm::SmallVector<mlir::Operation*> ops;
	for (auto& operation : fun.getBody().getOps())
		ops.push_back(&operation);

	for (auto* operation : ops)
	{
		if (not mlir::isa<mlir::rlc::ReturnStatement>(operation) and
				not mlir::isa<mlir::rlc::Yield>(operation))
			continue;

		rewriter.setInsertionPoint(operation);
		auto newResumeIndexValue = rewriter.create<mlir::rlc::Constant>(
				fun.getLoc(), mlir::rlc::ActionResumptions::doneIndex);

		rewriter.create<mlir::rlc::BuiltinAssignOp>(
				fun.getLoc(), resumeIndex, newResumeIndexValue);
	}
}

static llvm::DenseMap<int64_t, mlir::Block*> splitActionBlocks(
		mlir::rlc::FlatFunctionOp fun,
		mlir::IRRewriter& rewriter)
{
	llvm::DenseMap<int64_t, mlir::Block*> resumePoints;
	llvm::SmallVector<mlir::Block*, 4> blocksToAnalyze;

	for (auto& block : fun.getBlocks())
		blocksToAnalyze.push_back(&block);

	while (not blocksToAnalyze.empty())
	{
		auto& block = blocksToAnalyze.back();
		blocksToAnalyze.pop_back();

		for (auto iter = block->begin(); iter != block->end(); iter++)
		{
			auto casted = mlir::dyn_cast<mlir::rlc::ActionStatement>(*iter);
			if (casted == nullptr)
				continue;

			resumePoints[casted.getId()] =
					rewriter.splitBlock(block, std::next(iter));
			blocksToAnalyze.push_back(resumePoints[casted.getId()]);

			rewriter.setInsertionPoint(casted);

			rewriter.create<mlir::rlc::Yield>(casted.getLoc());
			rewriter.eraseOp(casted);

			break;
		}
	}

	return resumePoints;
}

static void removeCurrentActionResumeIndices(mlir::Operation* root)
{
	llvm::SmallVector<mlir::rlc::CurrentActionResumeIndex> indices;

	root->walk([&](mlir::rlc::CurrentActionResumeIndex index) {
		indices.push_back(index);
	});

	for (auto index : indices)
		index.erase();
}

// pattern matches the pattern
// resume_index = member_access(state, 0)
// store resume_index, current
// resume_index = member_access(state, 0)
// switch(resume_index)
static void removeSwitch(
		mlir::IRRewriter& rewriter, mlir::rlc::FlatFunctionOp funOp)
{
	assert(
			std::distance(
					funOp.getBody().getOps<mlir::rlc::SelectBranch>().begin(),
					funOp.getBody().getOps<mlir::rlc::SelectBranch>().end()) == 1);
	auto switchOp = *funOp.getBody().getOps<mlir::rlc::SelectBranch>().begin();
	if (std::distance(
					switchOp->getBlock()
							->getOps<mlir::rlc::CurrentActionResumeIndex>()
							.begin(),
					switchOp->getBlock()
							->getOps<mlir::rlc::CurrentActionResumeIndex>()
							.end()) != 1)
	{
		funOp.dump();
		abort();
	}
	auto index = *switchOp->getBlock()
										->getOps<mlir::rlc::CurrentActionResumeIndex>()
										.begin();

	auto* realSucessor = switchOp.getSuccessor(index.getIndex());

	rewriter.setInsertionPoint(switchOp);
	rewriter.replaceOpWithNewOp<mlir::rlc::Branch>(switchOp, realSucessor);
	mlir::rlc::pruneUnrechableBlocks(funOp.getBody(), rewriter);
	index.erase();
}

static void dropUselessDestructors(
		mlir::IRRewriter& rewriter, mlir::rlc::FlatFunctionOp funOp)
{
	llvm::SmallVector<mlir::rlc::CallOp, 4> ops;
	for (auto call : funOp.getBody().getOps<mlir::rlc::CallOp>())
		ops.push_back(call);
	mlir::DominanceInfo dominance(funOp);

	for (auto op : ops)
	{
		for (auto operand : op.getArgOperands())
		{
			if (operand != nullptr and dominance.properlyDominates(operand, op))
				continue;

			op.erase();
			break;
		}
	}
}

static mlir::rlc::FlatFunctionOp createDispatcher(
		mlir::rlc::FlatFunctionOp fun, int64_t actionId, mlir::IRRewriter& rewriter)
{
	rewriter.setInsertionPointAfter(fun);

	mlir::IRMapping mapping;
	auto dispatcher = mlir::cast<mlir::rlc::FlatFunctionOp>(
			rewriter.clone(*fun.getOperation(), mapping));

	std::string name =
			fun.getUnmangledName().str() + "_dispatch_" + std::to_string(actionId);

	dispatcher.setUnmangledName(rewriter.getStringAttr(name));

	auto switches = dispatcher.getBody().getOps<mlir::rlc::SelectBranch>();

	assert(std::distance(switches.begin(), switches.end()) == 1);

	auto switchOp = *switches.begin();

	assert(actionId >= 0);

	mlir::Block* target = switchOp.getSuccessorFromIndex(actionId);
	assert(target != nullptr);

	rewriter.setInsertionPoint(switchOp);
	rewriter.replaceOpWithNewOp<mlir::rlc::Branch>(switchOp, target);

	mlir::rlc::pruneUnrechableBlocks(dispatcher.getBody(), rewriter);

	return dispatcher;
}

// rewrite action so that the resume index is loaded from the coroutine frame
// and then jumps to the action with the given resume index
static mlir::LogicalResult actionsToBraches(mlir::rlc::FlatFunctionOp fun)
{
	mlir::IRRewriter rewriter(fun.getContext());

	mlir::Block& entry = *fun.getBlocks().begin();
	auto* everythingElse = rewriter.splitBlock(&entry, entry.begin());

	rewriter.setInsertionPoint(&entry, entry.begin());
	auto routineIndex = rewriter.create<mlir::rlc::MemberAccess>(
			fun.getLoc(), entry.getArgument(0), 0);

	insertTerminatorResumptionIndexStore(fun, rewriter, routineIndex);
	auto resumePoints = splitActionBlocks(fun, rewriter);
	// the entry has id 0, as the index of a frame that has not started
	resumePoints[mlir::rlc::ActionResumptions::entryIndex] = everythingElse;
	llvm::SmallVector<mlir::Block*, 2> sortedResumePoints(resumePoints.size());
	llvm::SmallVector<int64_t, 2> resumptionIndexes(resumePoints.size());

	for (const auto& pair : llvm::enumerate(resumePoints))
	{
		sortedResumePoints[pair.index()] = pair.value().second;
		resumptionIndexes[pair.index()] = pair.value().getFirst();
	}

	rewriter.setInsertionPoint(&entry, entry.end());
	rewriter.create<mlir::rlc::SelectBranch>(
			fun.getLoc(),
			routineIndex,
			rewriter.getI64ArrayAttr(resumptionIndexes),
			sortedResumePoints);
	return mlir::success();
}

static llvm::DenseMap<int64_t, mlir::rlc::FlatFunctionOp> createDispatchers(
		mlir::rlc::FlatFunctionOp fun)
{
	mlir::IRRewriter rewriter(fun.getContext());

	llvm::DenseMap<int64_t, mlir::rlc::FlatFunctionOp> dispatchers;
	llvm::SmallVector<int64_t> actionIds = { 0 };

	// Collect IDs before lowering erases the ActionStatements.
	fun.walk([&](mlir::rlc::ActionStatement action) {
		if (mlir::rlc::isSynthetic(action))
			return;
		actionIds.push_back(action.getId());
	});

	if (mlir::failed(actionsToBraches(fun)))
		return dispatchers;

	for (int64_t actionId : actionIds)
		dispatchers[actionId] = createDispatcher(fun, actionId, rewriter);

	return dispatchers;
}

static void inlineInCallers(
		mlir::rlc::FlatFunctionOp fun,
		llvm::ArrayRef<mlir::rlc::Reference> references)
{
	mlir::IRRewriter rewriter(fun.getContext());

	assert(
			std::distance(
					fun.getResult().getUses().begin(), fun.getResult().getUses().end()) ==
			0);

	for (auto referenceToGlobal : references)
	{
		mlir::IRMapping mapping;
		rewriter.cloneRegionBefore(
				fun.getBody(),
				*referenceToGlobal->getParentRegion(),
				referenceToGlobal->getParentRegion()->end(),
				mapping);

		assert(
				std::distance(
						referenceToGlobal.getResult().getUses().begin(),
						referenceToGlobal.getResult().getUses().end()) == 1);
		auto call =
				mlir::cast<mlir::rlc::CallOp>(*referenceToGlobal->getUsers().begin());
		assert(call.getResults().size() == 0);

		auto* inlinedEntry = mapping.getBlockMap().at(&fun.getBody().front());

		for (auto [blockArgument, value] :
				 llvm::zip(inlinedEntry->getArguments(), call.getArgOperands()))
			blockArgument.replaceAllUsesWith(value);

		inlinedEntry->eraseArguments(0, inlinedEntry->getNumArguments());

		auto currentBlock = call->getBlock();
		// split the block after the call, so we can jump to the inlined body and
		// then get back when the function is done by jumping into afterBlock
		auto iteratorAfterCall = llvm::find_if(
				call->getBlock()->getOperations(),
				[&](mlir::Operation& op) { return &op == call.getOperation(); });
		iteratorAfterCall++;
		auto* afterBlock = rewriter.splitBlock(currentBlock, iteratorAfterCall);
		rewriter.setInsertionPoint(call);
		call.erase();
		rewriter.mergeBlocks(inlinedEntry, currentBlock);

		fun.walk([&](mlir::rlc::Yield yield) {
			auto otherYield = mapping.getOperationMap().at(yield);
			rewriter.setInsertionPoint(otherYield);
			rewriter.replaceOpWithNewOp<mlir::rlc::Branch>(otherYield, afterBlock);
		});

		auto caller =
				mlir::cast<mlir::rlc::FlatFunctionOp>(referenceToGlobal->getParentOp());
		referenceToGlobal.erase();
		removeSwitch(rewriter, caller);
		dropUselessDestructors(rewriter, caller);
	}
	fun.erase();
}

static size_t countOps(mlir::Operation* root)
{
	size_t count = 0;

	root->walk([&](mlir::Operation* op) { ++count; });

	return count;
}

static void printMostDuplicatedLocations(
		mlir::Operation* root, size_t topN = 30)
{
	llvm::DenseMap<mlir::Location, size_t> counts;

	root->walk([&](mlir::Operation* op) { ++counts[op->getLoc()]; });

	llvm::SmallVector<std::pair<mlir::Location, size_t>> sorted(
			counts.begin(), counts.end());

	llvm::sort(
			sorted, [](const auto& a, const auto& b) { return a.second > b.second; });

	llvm::errs() << "\n=== MOST DUPLICATED LOCATIONS ===\n";

	for (size_t i = 0; i < std::min(topN, sorted.size()); ++i)
	{
		llvm::errs() << sorted[i].second << " copies | ";
		sorted[i].first.print(llvm::errs());
		llvm::errs() << "\n";
	}
}

static void cleanupYields(mlir::Operation* root)
{
	// at this point the ir is fully flat, except yields that return values,
	// which include the destructors invocations of variables.
	// Therefore we move the destructor invocation before the yield, and if
	// one of those variables was to be returned, we emit the copy first
	mlir::IRRewriter rewriter(root->getContext());

	llvm::SmallVector<mlir::rlc::Yield, 4> yields;
	root->walk([&](mlir::rlc::Yield yield) { yields.push_back(yield); });

	for (auto yield : yields)
	{
		if (yield.getOnEnd().empty())
			continue;

		rewriter.setInsertionPoint(yield);

		// A function that returns a reference must return the referred value
		// itself. A copy lives in the callee's frame, so the returned
		// reference would dangle.
		auto function = yield->getParentOfType<mlir::rlc::FlatFunctionOp>();
		bool returnsReference =
				function and not function.getResultTypes().empty() and
				mlir::isa<mlir::rlc::ReferenceType>(function.getResultTypes()[0]);

		size_t i = 0;
		for (auto arg : yield.getOperands())
		{
			if (returnsReference)
				break;
			auto copy = rewriter.create<mlir::rlc::CopyOp>(
					yield.getLoc(), arg.getType(), arg);
			yield.setOperand(i++, copy);
		}

		llvm::SmallVector<mlir::Operation*, 2> operations;

		for (auto& op : llvm::drop_end(yield.getOnEnd().front()))
			operations.push_back(&op);

		for (auto* op : operations)
			op->moveBefore(yield);

		while (!yield.getOnEnd().empty())
			rewriter.eraseBlock(&yield.getOnEnd().front());
	}
}
static mlir::FailureOr<int64_t> getSelectedActionId(mlir::rlc::CallOp call)
{
	for (auto& op : llvm::reverse(
					 llvm::make_range(call->getBlock()->begin(), call->getIterator())))
	{
		if (auto index = mlir::dyn_cast<mlir::rlc::CurrentActionResumeIndex>(&op))
			return index.getIndex();
	}

	return mlir::failure();
}

static mlir::LogicalResult redirectReferenceToDispatcher(
		mlir::rlc::Reference ref,
		const llvm::DenseMap<int64_t, mlir::rlc::FlatFunctionOp>& dispatchers,
		llvm::StringRef originalDispatcher)
{
	if (!ref.getResult().hasOneUse())
	{
		return mlir::rlc::logError(ref, "Multiple uses of");
	}

	auto call =
			mlir::dyn_cast<mlir::rlc::CallOp>(*ref.getResult().getUsers().begin());

	if (!call)
		return mlir::rlc::logError(call, "not a call");

	auto actionId = getSelectedActionId(call);
	if (mlir::failed(actionId))
		return mlir::rlc::logError(call, "cannot find action id");

	auto it = dispatchers.find(*actionId);
	if (it == dispatchers.end())
	{
		return mlir::success();
	}

	auto dispatcher = it->second;
	ref.setReferred(dispatcher.getMangledName());

	return mlir::success();
}

namespace mlir::rlc
{
#define GEN_PASS_DEF_ACTIONSTATEMENTSTOCOROPASS
#include "rlc/dialect/Passes.inc"

	struct ActionStatementsToCoroPass
			: impl::ActionStatementsToCoroPassBase<ActionStatementsToCoroPass>
	{
		using impl::ActionStatementsToCoroPassBase<
				ActionStatementsToCoroPass>::ActionStatementsToCoroPassBase;

		using DispatcherMap = llvm::DenseMap<int64_t, mlir::rlc::FlatFunctionOp>;

		void runOnOperation() override
		{
			llvm::SmallVector<mlir::rlc::FlatFunctionOp, 4> ops;
			for (auto f : getOperation().getOps<mlir::rlc::FlatFunctionOp>())
				if (not f.getBody().getOps<mlir::rlc::ActionStatement>().empty())
					ops.push_back(f);

			llvm::DenseMap<mlir::rlc::FlatFunctionOp, DispatcherMap> dispatchers;

			for (auto f : ops)
				dispatchers[f] = createDispatchers(f);

			cleanupYields(getOperation());

			llvm::StringMap<llvm::SmallVector<mlir::rlc::Reference, 4>> references;
			getOperation().walk([&](mlir::rlc::Reference ref) {
				references[ref.getReferred()].push_back(ref);
			});

			for (auto f : ops)
			{
				auto& specialized = dispatchers[f];
				auto& refs = references[f.getMangledName()];

				for (auto ref : refs)
				{
					if (mlir::failed(redirectReferenceToDispatcher(
									ref, specialized, f.getMangledName())))
					{
						signalPassFailure();
						return;
					}
				}
			}
			mlir::IRRewriter rewriter(getOperation().getContext());
			for (auto& coro : dispatchers)
			{
				dropUselessDestructors(rewriter, coro.getFirst());
				for (auto& dispatcher : coro.getSecond())
				{
					dropUselessDestructors(rewriter, dispatcher.getSecond());
				}
			}

			removeCurrentActionResumeIndices(getOperation());
		}
	};
}	 // namespace mlir::rlc
