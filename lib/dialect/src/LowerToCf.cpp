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
#include "llvm/ADT/DepthFirstIterator.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/StringSet.h"
#include <functional>
#include "llvm/ADT/TypeSwitch.h"
#include "mlir/IR/BuiltinDialect.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/TrivialCopy.hpp"
#include "rlc/dialect/conversion/TypeConverter.h"

static void mergeYieldsIntoSplittedBlock(
		llvm::MutableArrayRef<mlir::rlc::Yield> yields,
		mlir::Block* successor,
		mlir::IRRewriter& rewriter)
{
	if (yields.empty())
	{
		rewriter.eraseBlock(successor);
		return;
	}

	rewriter.eraseOp(&*successor->begin());
	if (yields.size() == 1)
	{
		rewriter.setInsertionPoint(yields.front());
		llvm::SmallVector<mlir::Operation*> toMove;
		for (auto& child : yields.front().getOps())
			toMove.push_back(&child);
		for (auto& child : toMove)
			if (not mlir::isa<mlir::rlc::Yield>(child))
				child->moveBefore(yields.front());
		rewriter.mergeBlocks(
				successor, yields.front()->getBlock(), mlir::ValueRange());
		yields.front().erase();
		return;
	}

	for (mlir::rlc::Yield yield : yields)
	{
		rewriter.setInsertionPoint(yield);
		llvm::SmallVector<mlir::Operation*> toMove;
		for (auto& child : yield.getOps())
			if (not mlir::isa<mlir::rlc::Yield>(child))
				toMove.push_back(&child);
		for (auto* op : toMove)
			op->moveBefore(yield);
		rewriter.create<mlir::rlc::Branch>(yield.getLoc(), successor);
		rewriter.eraseOp(yield);
	}
}

static llvm::SmallVector<mlir::rlc::Yield, 2> getYieldTerminators(auto& op)
{
	llvm::SmallVector<mlir::rlc::Yield, 2> terminators;
	for (auto& block : op.getBody())
	{
		for (auto& entry : block)
		{
			if (auto yield = mlir::dyn_cast<mlir::rlc::Yield>(entry))
				terminators.push_back(yield);
		}
	}
	return terminators;
}

static llvm::SmallVector<mlir::rlc::Yield, 2> getYieldTerminators(
		mlir::Region& region)
{
	llvm::SmallVector<mlir::rlc::Yield, 2> terminators;
	for (auto& block : region)
	{
		for (auto& entry : block)
		{
			if (auto yield = mlir::dyn_cast<mlir::rlc::Yield>(entry))
				terminators.push_back(yield);
		}
	}
	return terminators;
}

void mlir::rlc::pruneUnrechableBlocks(
		mlir::Region& op, mlir::IRRewriter& rewriter)
{
	if (op.empty())
		return;
	llvm::DenseSet<mlir::Block*> visited;
	for (auto block : llvm::depth_first(&op.front()))
		visited.insert(block);

	llvm::DenseSet<mlir::Block*> toErase;
	for (auto& b : op.getBlocks())
		if (not visited.contains(&b))
			toErase.insert(&b);

	for (auto& b : toErase)
	{
		b->dropAllReferences();
		b->dropAllDefinedValueUses();
		rewriter.eraseBlock(b);
	}
}

static void eraseYield(
		mlir::IRRewriter& rewriter,
		mlir::rlc::Yield yield,
		mlir::Operation* newTerminator)
{
	assert(yield.getOnEnd().getBlocks().size() <= 1);
	if (yield.getOnEnd().empty())
	{
		yield.erase();
		return;
	}

	yield.getOnEnd().front().getTerminator()->erase();
	rewriter.inlineBlockBefore(&yield.getOnEnd().front(), newTerminator);
	yield.erase();
}

struct FlatteningContext
{
	llvm::DenseMap<mlir::rlc::BreakStatement, mlir::Block*> destinationOfBreak;
	llvm::DenseMap<mlir::rlc::ContinueStatement, mlir::Block*>
			destinationOfContinue;
};

static mlir::LogicalResult flatten(
		mlir::rlc::WhileStatement op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	rewriter.setInsertionPoint(op);
	auto condTerminators = getYieldTerminators(op.getCondition());
	auto bodyTerminators = getYieldTerminators(op.getBody());

	auto* previousBlock = rewriter.getBlock();
	auto* afterBlock =
			rewriter.splitBlock(previousBlock, rewriter.getInsertionPoint());

	auto& conditionBlock = op.getCondition().front();
	auto& bodyBlock = op.getBody().front();

	op.walk<mlir::WalkOrder::PreOrder>([&](mlir::Operation* curr) {
		if (mlir::isa<mlir::rlc::WhileStatement>(curr) and curr != op)
			return mlir::WalkResult::skip();

		if (auto casted = mlir::dyn_cast<mlir::rlc::BreakStatement>(curr))
			ctx.destinationOfBreak[casted] = afterBlock;

		if (auto casted = mlir::dyn_cast<mlir::rlc::ContinueStatement>(curr))
			ctx.destinationOfContinue[casted] = &conditionBlock;

		return mlir::WalkResult::advance();
	});

	rewriter.inlineRegionBefore(op.getCondition(), afterBlock);

	rewriter.inlineRegionBefore(op.getBody(), afterBlock);

	rewriter.setInsertionPoint(previousBlock, previousBlock->end());
	rewriter.create<mlir::rlc::Branch>(op.getLoc(), &conditionBlock);

	for (auto yield : condTerminators)
	{
		rewriter.setInsertionPoint(yield);
		auto newTerminator = rewriter.create<mlir::rlc::CondBranch>(
				yield.getLoc(), yield.getArguments().front(), &bodyBlock, afterBlock);
		eraseYield(rewriter, yield, newTerminator);
	}

	for (auto yield : bodyTerminators)
	{
		rewriter.setInsertionPoint(yield);
		auto newTerminator =
				rewriter.create<mlir::rlc::Branch>(yield.getLoc(), &conditionBlock);
		eraseYield(rewriter, yield, newTerminator);
	}

	rewriter.eraseOp(op);

	return mlir::LogicalResult::success();
}

static mlir::LogicalResult flatten(
		mlir::rlc::ActionsStatement op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	auto parent = op->getParentOfType<mlir::rlc::FunctionOp>();
	rewriter.setInsertionPoint(op);
	auto location = op->getLoc();
	llvm::SmallVector<mlir::rlc::Yield, 2> actionsTerminators;
	llvm::SmallVector<mlir::Block*> actionsBlocks;

	for (auto& region : op.getActions())
	{
		auto terminatos = getYieldTerminators(region);
		for (auto terminator : terminatos)
			actionsTerminators.emplace_back(terminator);
		actionsBlocks.emplace_back(&region.front());
	}

	auto* previousBlock = rewriter.getBlock();
	auto* afterBlock =
			rewriter.splitBlock(previousBlock, rewriter.getInsertionPoint());

	for (auto& region : op.getActions())
		rewriter.inlineRegionBefore(region, afterBlock);

	mergeYieldsIntoSplittedBlock(actionsTerminators, afterBlock, rewriter);

	rewriter.setInsertionPointToEnd(previousBlock);
	rewriter.create<mlir::rlc::FlatActionStatement>(location, actionsBlocks);

	return mlir::LogicalResult::success();
}

static mlir::LogicalResult flatten(
		mlir::rlc::ShortCircuitingOr op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	rewriter.setInsertionPoint(op);
	auto lhsTerminators = getYieldTerminators(op.getLhs());
	auto rhsTerminators = getYieldTerminators(op.getRhs());

	auto& lhsBlock = op.getLhs().front();
	auto& rhsBlock = op.getRhs().front();
	auto* previousBlock = rewriter.getBlock();
	auto* afterBlock =
			rewriter.splitBlock(previousBlock, rewriter.getInsertionPoint());

	rewriter.inlineRegionBefore(op.getLhs(), rewriter.getBlock());
	rewriter.inlineRegionBefore(op.getRhs(), afterBlock);

	rewriter.setInsertionPointToStart(&lhsBlock);
	auto boolToReturn = rewriter.create<mlir::rlc::UninitializedConstruct>(
			op.getLoc(), mlir::rlc::BoolType::get(rewriter.getContext()));

	rewriter.mergeBlocks(&lhsBlock, previousBlock, mlir::ValueRange());

	// redirect all rlhs yields to jump to either the exit or the rhs
	for (auto yield : lhsTerminators)
	{
		rewriter.setInsertionPoint(yield);
		// store the computed result of the right and into the actual result
		rewriter.create<mlir::rlc::BuiltinAssignOp>(
				op.getLoc(), boolToReturn, yield.getArguments()[0]);
		auto newTerminator = rewriter.create<mlir::rlc::CondBranch>(
				yield.getLoc(), boolToReturn, afterBlock, &rhsBlock);
		eraseYield(rewriter, yield, newTerminator);
	}

	// redirect all rhs yields to jump to the exit
	for (auto yield : rhsTerminators)
	{
		rewriter.setInsertionPoint(yield);
		// store the computed result of the right and into the actual result
		rewriter.create<mlir::rlc::BuiltinAssignOp>(
				op.getLoc(), boolToReturn, yield.getArguments()[0]);
		auto newTerminator =
				rewriter.create<mlir::rlc::Branch>(yield.getLoc(), afterBlock);
		eraseYield(rewriter, yield, newTerminator);
	}
	auto* parent = op->getParentOp();
	op.replaceAllUsesWith(boolToReturn.getResult());
	op.erase();

	return mlir::LogicalResult::success();
}

static mlir::LogicalResult flatten(
		mlir::rlc::ShortCircuitingAnd op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	rewriter.setInsertionPoint(op);
	auto lhsTerminators = getYieldTerminators(op.getLhs());
	auto rhsTerminators = getYieldTerminators(op.getRhs());

	auto& lhsBlock = op.getLhs().front();
	auto& rhsBlock = op.getRhs().front();
	auto* previousBlock = rewriter.getBlock();
	auto* afterBlock =
			rewriter.splitBlock(previousBlock, rewriter.getInsertionPoint());

	rewriter.inlineRegionBefore(op.getLhs(), rewriter.getBlock());
	rewriter.inlineRegionBefore(op.getRhs(), afterBlock);

	rewriter.setInsertionPointToStart(&lhsBlock);
	auto boolToReturn = rewriter.create<mlir::rlc::UninitializedConstruct>(
			op.getLoc(), mlir::rlc::BoolType::get(rewriter.getContext()));

	rewriter.mergeBlocks(&lhsBlock, previousBlock, mlir::ValueRange());

	// redirect all rlhs yields to jump to either the exit or the rhs
	for (auto yield : lhsTerminators)
	{
		rewriter.setInsertionPoint(yield);
		// store the computed result of the right and into the actual result
		rewriter.create<mlir::rlc::BuiltinAssignOp>(
				op.getLoc(), boolToReturn, yield.getArguments()[0]);
		auto newTerminator = rewriter.create<mlir::rlc::CondBranch>(
				yield.getLoc(), boolToReturn, &rhsBlock, afterBlock);
		eraseYield(rewriter, yield, newTerminator);
	}

	// redirect all rhs yields to jump to the exit
	for (auto yield : rhsTerminators)
	{
		rewriter.setInsertionPoint(yield);
		// store the computed result of the right and into the actual result
		rewriter.create<mlir::rlc::BuiltinAssignOp>(
				op.getLoc(), boolToReturn, yield.getArguments()[0]);
		auto newTerminator =
				rewriter.create<mlir::rlc::Branch>(yield.getLoc(), afterBlock);
		eraseYield(rewriter, yield, newTerminator);
	}
	auto* parent = op->getParentOp();
	op.replaceAllUsesWith(boolToReturn.getResult());
	op.erase();

	return mlir::LogicalResult::success();
}

static mlir::LogicalResult flatten(
		mlir::rlc::IfStatement op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	rewriter.setInsertionPoint(op);
	auto condTerminators = getYieldTerminators(op.getCondition());
	auto trueTerminators = getYieldTerminators(op.getTrueBranch());
	auto falseTerminators = getYieldTerminators(op.getElseBranch());

	auto& conditionBlock = op.getCondition().front();
	auto& trueBlock = op.getTrueBranch().front();
	auto& falseBlock = op.getElseBranch().front();
	auto* previousBlock = rewriter.getBlock();
	auto* afterBlock =
			rewriter.splitBlock(previousBlock, rewriter.getInsertionPoint());

	rewriter.inlineRegionBefore(op.getCondition(), rewriter.getBlock());

	rewriter.inlineRegionBefore(op.getElseBranch(), afterBlock);
	rewriter.inlineRegionBefore(op.getTrueBranch(), afterBlock);

	rewriter.mergeBlocks(&conditionBlock, previousBlock, mlir::ValueRange());

	for (auto yield : condTerminators)
	{
		rewriter.setInsertionPoint(yield);
		auto newTerminator = rewriter.create<mlir::rlc::CondBranch>(
				yield.getLoc(), yield.getArguments().front(), &trueBlock, &falseBlock);
		eraseYield(rewriter, yield, newTerminator);
	}

	llvm::copy(falseTerminators, std::back_inserter(trueTerminators));
	mergeYieldsIntoSplittedBlock(trueTerminators, afterBlock, rewriter);

	return mlir::LogicalResult::success();
}

static mlir::LogicalResult flatten(
		mlir::rlc::StatementList op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	rewriter.setInsertionPoint(op);
	auto terminators = getYieldTerminators(op);

	auto& entryBlock = op.getBody().front();
	auto* parentBlock = rewriter.getBlock();
	auto* after = rewriter.splitBlock(parentBlock, rewriter.getInsertionPoint());

	rewriter.inlineRegionBefore(op.getBody(), rewriter.getBlock());
	rewriter.mergeBlocks(&entryBlock, parentBlock, mlir::ValueRange());

	mergeYieldsIntoSplittedBlock(terminators, after, rewriter);

	return mlir::LogicalResult::success();
}

static mlir::LogicalResult flatten(
		mlir::rlc::DeclarationStatement op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	rewriter.setInsertionPointAfter(op);
	rewriter.create<mlir::rlc::VarNameOp>(op.getLoc(), op, op.getSymName());
	rewriter.setInsertionPoint(op);
	auto terminators = getYieldTerminators(op);
	assert(terminators.size() == 1);
	auto terminator = terminators.front();

	auto& entryBlock = op.getBody().front();
	auto* parentBlock = rewriter.getBlock();
	auto* after = rewriter.splitBlock(parentBlock, rewriter.getInsertionPoint());

	rewriter.inlineRegionBefore(op.getBody(), rewriter.getBlock());
	rewriter.mergeBlocks(&entryBlock, parentBlock, mlir::ValueRange());

	auto alloca = terminator.getArguments();
	rewriter.replaceOp(op, { alloca });

	rewriter.mergeBlocks(after, terminator->getBlock(), mlir::ValueRange());
	eraseYield(rewriter, terminator, terminator->getNextNode());

	return mlir::LogicalResult::success();
}

static mlir::LogicalResult flatten(
		mlir::rlc::ReturnStatement op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	if (op.getBody().empty())
	{
		assert(op.getResult() == mlir::rlc::VoidType::get(op.getContext()));
		rewriter.replaceOpWithNewOp<mlir::LLVM::ReturnOp>(op, mlir::ValueRange());
		return mlir::LogicalResult::success();
	}
	rewriter.setInsertionPoint(op);

	auto& entryBlock = op.getBody().front();
	auto* parentBlock = rewriter.getBlock();

	rewriter.inlineRegionBefore(op.getBody(), rewriter.getBlock());
	rewriter.mergeBlocks(&entryBlock, parentBlock, mlir::ValueRange());
	rewriter.eraseOp(op);

	return mlir::LogicalResult::success();
}

static mlir::LogicalResult flatten(
		mlir::rlc::ExpressionStatement op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	rewriter.setInsertionPoint(op);
	auto terminators = getYieldTerminators(op);

	auto& entryBlock = op.getBody().front();
	auto* parentBlock = rewriter.getBlock();
	auto* after = rewriter.splitBlock(parentBlock, rewriter.getInsertionPoint());

	rewriter.inlineRegionBefore(op.getBody(), rewriter.getBlock());
	rewriter.mergeBlocks(&entryBlock, parentBlock, mlir::ValueRange());

	mergeYieldsIntoSplittedBlock(terminators, after, rewriter);

	return mlir::LogicalResult::success();
}

// the body of an expression block is inlined where the expression is, and
// the value it yields replaces the expression. The body yields once, at its
// end, a value declared in its first block, which dominates the code after
// the expression.
static mlir::LogicalResult flatten(
		mlir::rlc::ExpressionBlockOp op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	auto terminators = getYieldTerminators(op);
	if (terminators.size() != 1 or terminators.front().getArguments().size() != 1)
		return mlir::rlc::logError(
				op, "internal error: an expression block must yield its value once");
	op.getResult().replaceAllUsesWith(terminators.front().getArguments()[0]);

	rewriter.setInsertionPoint(op);
	auto& entryBlock = op.getBody().front();
	auto* parentBlock = rewriter.getBlock();
	auto* after = rewriter.splitBlock(parentBlock, rewriter.getInsertionPoint());

	rewriter.inlineRegionBefore(op.getBody(), rewriter.getBlock());
	rewriter.mergeBlocks(&entryBlock, parentBlock, mlir::ValueRange());

	mergeYieldsIntoSplittedBlock(terminators, after, rewriter);

	return mlir::LogicalResult::success();
}

static mlir::LogicalResult flatten(
		mlir::rlc::BreakStatement op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	if (ctx.destinationOfBreak.find(op) == ctx.destinationOfBreak.end())
	{
		return mlir::failure();
	}
	assert(op.getOnEnd().front().getOperations().size() == 1);
	auto terminatingYield =
			mlir::dyn_cast<mlir::rlc::Yield>(op.getOnEnd().front().front());
	terminatingYield->moveBefore(op);

	rewriter.setInsertionPoint(op);
	auto newBranch = rewriter.replaceOpWithNewOp<mlir::rlc::Branch>(
			op, ctx.destinationOfBreak[op]);

	eraseYield(rewriter, terminatingYield, newBranch);

	return mlir::LogicalResult::success();
}

static mlir::LogicalResult flatten(
		mlir::rlc::ContinueStatement op,
		mlir::IRRewriter& rewriter,
		FlatteningContext& ctx)
{
	rewriter.setInsertionPoint(op);
	if (ctx.destinationOfContinue.find(op) == ctx.destinationOfContinue.end())
	{
		return mlir::failure();
	}
	assert(op.getOnEnd().front().getOperations().size() == 1);
	auto terminatingYield =
			mlir::dyn_cast<mlir::rlc::Yield>(op.getOnEnd().front().front());
	terminatingYield->moveBefore(op);

	rewriter.setInsertionPoint(op);
	auto newBranch = rewriter.replaceOpWithNewOp<mlir::rlc::Branch>(
			op, ctx.destinationOfContinue[op]);

	eraseYield(rewriter, terminatingYield, newBranch);
	return mlir::LogicalResult::success();
}

// Flattens the first operation at or after start, in the order of the blocks,
// that has a body, and sets start to where the search has to continue: what
// comes before is flat already, and stays so. Sets start to null when there is
// none left.
static mlir::LogicalResult flattenNext(
		mlir::Operation*& start,
		mlir::IRRewriter& rewriter,
		FlatteningContext& context)
{
	auto* op = start;
	auto* block = op->getBlock();
	auto* previous = op->getPrevNode();
	bool flattened = true;
	auto result =
			llvm::TypeSwitch<mlir::Operation*, mlir::LogicalResult>(op)
					.Case<
							mlir::rlc::ReturnStatement,
							mlir::rlc::IfStatement,
							mlir::rlc::StatementList,
							mlir::rlc::ExpressionStatement,
							mlir::rlc::ExpressionBlockOp,
							mlir::rlc::DeclarationStatement,
							mlir::rlc::WhileStatement,
							mlir::rlc::ActionsStatement,
							mlir::rlc::ShortCircuitingAnd,
							mlir::rlc::ShortCircuitingOr,
							mlir::rlc::BreakStatement,
							mlir::rlc::ContinueStatement>([&](auto statement) {
						return flatten(statement, rewriter, context);
					})
					.Default([&](mlir::Operation*) {
						flattened = false;
						return mlir::success();
					});
	if (result.failed())
		return result;

	// the body of a flattened operation takes its place in the same block, and
	// in the ones after it
	if (not flattened)
		start = op->getNextNode();
	else if (previous != nullptr)
		start = previous->getNextNode();
	else
		start = block->empty() ? nullptr : &block->front();

	while (start == nullptr)
	{
		block = block->getNextNode();
		if (block == nullptr)
			break;
		start = block->empty() ? nullptr : &block->front();
	}
	return mlir::success();
}

static mlir::LogicalResult squashCF(
		mlir::rlc::FunctionOp& op, mlir::IRRewriter& rewriter)
{
	FlatteningContext flatteningContext;
	if (op.getBody().empty() or op.getBody().front().empty())
		return mlir::success();

	auto* next = &op.getBody().front().front();
	while (next != nullptr)
		if (flattenNext(next, rewriter, flatteningContext).failed())
			return mlir::failure();
	return mlir::success();
}

// Keep the overload available throughout template and action lowering. Once
// all direct calls are known, copy in place and discard the unused function.
// An address-taken overload still needs its callable implementation.
static void lowerTrivialCopies(mlir::ModuleOp module, mlir::IRRewriter& rewriter)
{
	using namespace mlir::rlc;
	for (auto fun : llvm::make_early_inc_range(module.getOps<FunctionOp>()))
	{
		if (!isTrivialCopy(fun))
			continue;
		for (auto* user : llvm::make_early_inc_range(fun.getResult().getUsers()))
		{
			auto call = mlir::dyn_cast<CallOp>(user);
			if (!call || call.getCallee() != fun.getResult())
				continue;
			rewriter.setInsertionPoint(call);
			auto dest = call.getArgs()[0];
			auto source = call.getArgs()[1];
			if (auto index = trivialCopyMemberIndex(fun.getFunctionType()))
			{
				rewriter.create<SetActiveEntryOp>(call.getLoc(), dest, *index);
				dest = rewriter.create<ValueUpcastOp>(
						call.getLoc(), source.getType(), dest);
			}
			rewriter.replaceOpWithNewOp<MemMove>(call, dest, source);
		}
		if (fun.getResult().use_empty())
			rewriter.eraseOp(fun);
	}
}

// const NAME = function(): the flattened function that produces the value.
static mlir::rlc::FlatFunctionOp findGlobalInitializer(
		mlir::ModuleOp module, mlir::rlc::ConstantGlobalOp global)
{
	auto callee =
			mlir::cast<mlir::FlatSymbolRefAttr>(global.getValues()).getValue();
	for (auto fun : module.getOps<mlir::rlc::FlatFunctionOp>())
		if (fun.getUnmangledName() == callee and not fun.getIsMemberFunction() and
				fun.getFunctionType().getNumInputs() == 0 and
				fun.getFunctionType().getNumResults() == 1 and
				fun.getFunctionType().getResult(0) == global.getType())
			return fun;

	auto _ = mlir::rlc::logError(
			global,
			"Could not find the function " + callee.str() + " used to initialize " +
					global.getName().str());
	return nullptr;
}

// Collects the initialized globals read, directly or through calls, by the
// function with the given mangled name.
static void collectGlobalDependencies(
		llvm::StringRef function,
		const llvm::StringMap<mlir::rlc::FlatFunctionOp>& functions,
		const llvm::StringSet<>& initializedGlobals,
		llvm::StringSet<>& visited,
		llvm::SetVector<llvm::StringRef>& out)
{
	if (not visited.insert(function).second)
		return;
	auto fun = functions.find(function);
	if (fun == functions.end())
		return;
	mlir::rlc::FlatFunctionOp found = fun->second;
	found.walk([&](mlir::rlc::Reference ref) {
		auto name = ref.getReferred();
		if (initializedGlobals.contains(name))
			out.insert(initializedGlobals.find(name)->first());
		else
			collectGlobalDependencies(
					name, functions, initializedGlobals, visited, out);
	});
}

// Emits an internal function that computes every global initialized by a
// call, ordered so that each global is written before any initializer that
// reads it, and marks it to be run when the process starts.
static mlir::LogicalResult emitGlobalsInitializer(
		mlir::ModuleOp module,
		llvm::ArrayRef<mlir::rlc::FlatConstantGlobalOp> globals,
		mlir::IRRewriter& rewriter)
{
	if (globals.empty())
		return mlir::success();

	llvm::StringMap<mlir::rlc::FlatFunctionOp> functions;
	for (auto fun : module.getOps<mlir::rlc::FlatFunctionOp>())
		functions[fun.getMangledName()] = fun;

	llvm::StringSet<> initializedNames;
	for (auto global : globals)
		initializedNames.insert(global.getName());

	llvm::StringMap<mlir::rlc::FlatConstantGlobalOp> byName;
	llvm::StringMap<llvm::SetVector<llvm::StringRef>> dependencies;
	for (auto global : globals)
	{
		byName[global.getName()] = global;
		llvm::StringSet<> visited;
		collectGlobalDependencies(
				mlir::cast<mlir::FlatSymbolRefAttr>(global.getValues()).getValue(),
				functions,
				initializedNames,
				visited,
				dependencies[global.getName()]);
	}

	// depth first topological sort, reporting cycles
	llvm::SmallVector<mlir::rlc::FlatConstantGlobalOp, 4> ordered;
	llvm::StringMap<int> state;	 // 1 = in progress, 2 = done
	std::function<mlir::LogicalResult(mlir::rlc::FlatConstantGlobalOp)> visit =
			[&](mlir::rlc::FlatConstantGlobalOp global) -> mlir::LogicalResult {
		auto& current = state[global.getName()];
		if (current == 2)
			return mlir::success();
		if (current == 1)
			return mlir::rlc::logError(
					global,
					"The initialization of global " + global.getName().str() +
							" depends on its own value");
		current = 1;
		for (auto dependency : dependencies[global.getName()])
			if (visit(byName[dependency]).failed())
				return mlir::failure();
		state[global.getName()] = 2;
		ordered.push_back(global);
		return mlir::success();
	};
	for (auto global : globals)
		if (visit(global).failed())
			return mlir::failure();

	auto* context = module.getContext();
	// The code that initializes a global points to its declaration. Debug
	// info needs a file and a line, so if the declaration has none the
	// location of the initializing function is used instead.
	auto initializerLoc = [&](mlir::rlc::FlatConstantGlobalOp global) {
		if (mlir::isa<mlir::FileLineColLoc>(global.getLoc()))
			return global.getLoc();
		auto calleeName =
				mlir::cast<mlir::FlatSymbolRefAttr>(global.getValues()).getValue();
		return functions[calleeName].getLoc();
	};
	auto loc = initializerLoc(ordered.front());
	rewriter.setInsertionPointToEnd(module.getBody());
	auto initType = mlir::FunctionType::get(
			context, {}, { mlir::rlc::VoidType::get(context) });
	auto init = rewriter.create<mlir::rlc::FlatFunctionOp>(
			loc,
			initType,
			"_initialize_globals",
			mlir::rlc::FunctionInfoAttr::get(context, llvm::ArrayRef<llvm::StringRef>()),
			false);
	rewriter.createBlock(&init.getBody());
	for (auto global : ordered)
	{
		auto calleeName =
				mlir::cast<mlir::FlatSymbolRefAttr>(global.getValues()).getValue();
		auto callee = functions[calleeName];
		auto callLoc = initializerLoc(global);
		auto ref = rewriter.create<mlir::rlc::Reference>(
				callLoc, callee.getFunctionType(), calleeName);
		auto value = rewriter.create<mlir::rlc::CallOp>(callLoc, ref, false);
		auto destination = rewriter.create<mlir::rlc::Reference>(
				callLoc, global.getType(), global.getName());
		// the global takes ownership of the returned value
		rewriter.create<mlir::rlc::MemMove>(
				callLoc, destination, value.getResult(0));
	}
	rewriter.create<mlir::rlc::Yield>(loc, mlir::ValueRange());

	module->setAttr(
			"rlc.globals_initializer",
			mlir::FlatSymbolRefAttr::get(context, init.getMangledName()));
	return mlir::success();
}

static mlir::LogicalResult flattenModule(mlir::ModuleOp op)
{
	mlir::IRRewriter rewriter(op.getContext());
	lowerTrivialCopies(op, rewriter);

	llvm::SmallVector<mlir::rlc::FunctionOp, 2> ops(
			op.getOps<mlir::rlc::FunctionOp>());

	assert(op.verify().succeeded());
	for (auto f : ops)
	{
		assert(f.verify().succeeded());
		if (auto res = squashCF(f, rewriter); res.failed())
			return res;

		rewriter.setInsertionPoint(f);
		auto newF = rewriter.create<mlir::rlc::FlatFunctionOp>(
				f.getLoc(),
				f.getFunctionType(),
				f.getUnmangledName(),
				f.getInfo(),
				f.getIsMemberFunction());
		if (f->hasAttr(mlir::rlc::neverInlineAttrName))
			newF->setAttr(mlir::rlc::neverInlineAttrName, rewriter.getUnitAttr());

		rewriter.cloneRegionBefore(
				f.getBody(), newF.getBody(), newF.getBody().begin());

		mlir::rlc::pruneUnrechableBlocks(newF.getBody(), rewriter);

		rewriter.setInsertionPoint(f);
		llvm::SmallVector<mlir::OpOperand*> operands;
		for (auto& use : f.getResult().getUses())
			operands.push_back(&use);

		for (auto& use : operands)
		{
			if (mlir::isa<mlir::rlc::FunctionMetadataOp>(use->getOwner()))
			{
				use->set(newF);
			}
			else
			{
				rewriter.setInsertionPoint(use->getOwner());

				auto ref = rewriter.create<mlir::rlc::Reference>(
						use->getOwner()->getLoc(), f.getFunctionType(), f.getMangledName());
				use->set(ref);
			}
		}

		rewriter.eraseOp(f);
	}

	// rewrite globals to use references
	llvm::SmallVector<mlir::rlc::ConstantGlobalOp, 2> globals(
			op.getOps<mlir::rlc::ConstantGlobalOp>());
	llvm::SmallVector<mlir::rlc::FlatConstantGlobalOp, 2> initializedGlobals;
	for (auto global : globals)
	{
		rewriter.setInsertionPoint(global);
		mlir::Attribute values = global.getValues();
		if (global.isInitializedByCall())
		{
			auto callee = findGlobalInitializer(op, global);
			if (not callee)
				return mlir::failure();
			values =
					mlir::FlatSymbolRefAttr::get(op.getContext(), callee.getMangledName());
		}
		auto flat = rewriter.create<mlir::rlc::FlatConstantGlobalOp>(
				global.getDeclarationLoc(), global.getType(), values, global.getName());
		if (flat.isInitializedByCall())
			initializedGlobals.push_back(flat);
		llvm::SmallVector<mlir::OpOperand*> operands;
		for (auto& use : global.getResult().getUses())
			operands.push_back(&use);

		for (auto& use : operands)
		{
			rewriter.setInsertionPoint(use->getOwner());

			auto ref = rewriter.create<mlir::rlc::Reference>(
					use->getOwner()->getLoc(),
					global.getResult().getType(),
					global.getName());
			use->set(ref);
		}

		global.erase();
	}

	return emitGlobalsInitializer(op, initializedGlobals, rewriter);
}

namespace mlir::rlc
{
#define GEN_PASS_DEF_LOWERTOCFPASS
#include "rlc/dialect/Passes.inc"

	struct LowerToCfPass: impl::LowerToCfPassBase<LowerToCfPass>
	{
		using impl::LowerToCfPassBase<LowerToCfPass>::LowerToCfPassBase;

		void runOnOperation() override
		{
			if (flattenModule(getOperation()).failed())
				signalPassFailure();
		}
	};
}	 // namespace mlir::rlc
