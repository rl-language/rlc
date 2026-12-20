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
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/conversion/TypeConverter.h"

namespace mlir::rlc
{
	// true if the region holds an expression, as opposed to a list of
	// statements
	static bool isExpressionRegion(mlir::Region* region)
	{
		auto* parent = region->getParentOp();
		if (mlir::isa<
						mlir::rlc::ExpressionStatement,
						mlir::rlc::DeclarationStatement,
						mlir::rlc::ReturnStatement,
						mlir::rlc::InitializerListOp,
						mlir::rlc::ShortCircuitingAnd,
						mlir::rlc::ShortCircuitingOr>(parent))
			return true;
		if (auto casted = mlir::dyn_cast<mlir::rlc::IfStatement>(parent))
			return region == &casted.getCondition();
		if (auto casted = mlir::dyn_cast<mlir::rlc::WhileStatement>(parent))
			return region == &casted.getCondition();
		if (auto casted = mlir::dyn_cast<mlir::rlc::ForLoopStatement>(parent))
			return region == &casted.getRangeExpression();
		if (auto casted = mlir::dyn_cast<mlir::rlc::ForFieldStatement>(parent))
			return region == &casted.getCondition();
		return false;
	}

	// Returns the statement that holds the expression op, or null if op is not
	// part of an expression. inWhileCondition is set when op is part of the
	// condition of a while loop, which runs more than once.
	static mlir::Operation* findEnclosingStatement(
			mlir::Operation* op, bool& inWhileCondition)
	{
		inWhileCondition = false;
		mlir::Operation* statement = op;
		while (isExpressionRegion(statement->getParentRegion()))
		{
			auto* parent = statement->getParentOp();
			if (auto casted = mlir::dyn_cast<mlir::rlc::WhileStatement>(parent))
				if (statement->getParentRegion() == &casted.getCondition())
					inWhileCondition = true;
			statement = parent;
		}
		if (statement == op)
			return nullptr;
		return statement;
	}

#define GEN_PASS_DEF_LOWERINITIALIZERLISTSPASS
#define GEN_PASS_DEF_CONSTANTARRAYTOGLOBALPASS
#include "rlc/dialect/Passes.inc"

	static mlir::Value rewriteAsInitialization(
			mlir::rlc::InitializerListOp initializerList, mlir::IRRewriter& rewriter)
	{
		auto variable = rewriter.create<mlir::rlc::UninitializedConstruct>(
				initializerList.getLoc(), initializerList.getResult().getType());

		auto yield = mlir::cast<mlir::rlc::Yield>(
				initializerList.getBody().front().getTerminator());
		while (initializerList.getBody().front().getOperations().size() != 1)
		{
			auto& op = initializerList.getBody().front().front();
			op.moveBefore(variable);
		}
		for (int64_t i = 0; i < static_cast<int64_t>(yield.getArguments().size());
				 i++)
		{
			auto index =
					rewriter.create<mlir::rlc::Constant>(initializerList.getLoc(), i);
			auto member = rewriter.create<mlir::rlc::ArrayAccess>(
					initializerList.getLoc(), variable, index);
			rewriter.create<mlir::rlc::AssignOp>(
					initializerList.getLoc(), member, yield.getArguments()[i]);
		}
		return variable;
	}

	// primitive values are copied by copying their bytes, so they can be
	// assigned to the elements of an uninitialized array
	static bool isTriviallyCopyable(mlir::Type t)
	{
		if (mlir::isa<
						mlir::rlc::IntegerType,
						mlir::rlc::BoolType,
						mlir::rlc::FloatType>(t))
			return true;
		if (auto type = mlir::dyn_cast<mlir::rlc::ArrayType>(t))
			return isTriviallyCopyable(type.getUnderlying());
		return false;
	}

	// Lists of other values become a variable declared before the statement
	// that holds the list, initialized and then assigned element by element,
	// so that the elements are copied by their assign functions and the array
	// is destroyed with the other variables of its scope.
	static mlir::FailureOr<mlir::Value> rewriteAsDeclaration(
			mlir::rlc::InitializerListOp initializerList,
			mlir::IRRewriter& rewriter,
			size_t index)
	{
		bool inWhileCondition = false;
		auto* statement =
				findEnclosingStatement(initializerList, inWhileCondition);
		if (statement == nullptr or inWhileCondition)
			return initializerList.emitError(
					"lists of values that are not primitive types cannot be used in "
					"the condition of a while loop, declare them before the loop");

		auto location = initializerList.getLoc();
		auto type = initializerList.getResult().getType();
		rewriter.setInsertionPoint(statement);
		auto declaration = rewriter.create<mlir::rlc::DeclarationStatement>(
				location, type, ("$list_" + llvm::Twine(index)).str());
		rewriter.createBlock(&declaration.getBody());
		auto construct = rewriter.create<mlir::rlc::ConstructOp>(location, type);
		rewriter.create<mlir::rlc::Yield>(
				location, mlir::ValueRange({ construct }));

		auto& body = initializerList.getBody().front();
		auto yield = mlir::cast<mlir::rlc::Yield>(body.getTerminator());
		while (&body.front() != yield.getOperation())
			body.front().moveBefore(statement);

		rewriter.setInsertionPoint(statement);
		for (auto [i, element] : llvm::enumerate(yield.getArguments()))
		{
			auto statementOp =
					rewriter.create<mlir::rlc::ExpressionStatement>(location);
			rewriter.createBlock(&statementOp.getBody());
			auto constant = rewriter.create<mlir::rlc::Constant>(
					location, static_cast<int64_t>(i));
			auto member = rewriter.create<mlir::rlc::ArrayAccess>(
					location, declaration, constant);
			rewriter.create<mlir::rlc::AssignOp>(location, member, element);
			rewriter.create<mlir::rlc::Yield>(location);
			rewriter.setInsertionPoint(statement);
		}
		return mlir::Value(declaration);
	}

	static mlir::rlc::FlatConstantGlobalOp rewriteAsGlobal(
			llvm::StringRef name, mlir::rlc::Constant op, mlir::IRRewriter& rewriter)
	{
		rewriter.setInsertionPoint(op);
		auto global = rewriter.create<mlir::rlc::FlatConstantGlobalOp>(
				op.getLoc(),
				op.getResult().getType(),
				mlir::cast<mlir::ArrayAttr>(op.getValue()),
				name);

		for (auto& use : op.getResult().getUses())
		{
			rewriter.setInsertionPoint(use.getOwner());
			use.assign(rewriter.create<mlir::rlc::Reference>(
					op.getLoc(), global.getType(), global.getName()));
		}

		op.erase();
		return global;
	}

	struct ConstantArrayToGlobalPass
			: impl::ConstantArrayToGlobalPassBase<ConstantArrayToGlobalPass>
	{
		using impl::ConstantArrayToGlobalPassBase<
				ConstantArrayToGlobalPass>::ConstantArrayToGlobalPassBase;

		void runOnOperation() override
		{
			llvm::SmallVector<mlir::rlc::Constant, 4> toGlobals;
			mlir::IRRewriter rewriter(&getContext());
			size_t emittedGlobals = 0;

			getOperation().walk([&](mlir::rlc::Constant initializer) {
				if (mlir::isa<mlir::rlc::ArrayType>(initializer.getType()))
					toGlobals.push_back(initializer);
			});

			for (auto op : toGlobals)
			{
				auto global = rewriteAsGlobal(
						("constant_array_" + llvm::Twine(emittedGlobals)).str(),
						op,
						rewriter);
				global->moveBefore(
						getOperation().getBody(), getOperation().getBody()->begin());
				emittedGlobals++;
			}
		}
	};

	struct LowerInitializerListsPass
			: impl::LowerInitializerListsPassBase<LowerInitializerListsPass>
	{
		using impl::LowerInitializerListsPassBase<
				LowerInitializerListsPass>::LowerInitializerListsPassBase;

		void runOnOperation() override
		{
			llvm::SmallVector<mlir::rlc::InitializerListOp, 4> initializerLists;
			mlir::IRRewriter rewriter(&getContext());
			size_t emittedGlobals = 0;

			getOperation().walk([&](mlir::rlc::InitializerListOp initializer) {
				initializerLists.push_back(initializer);
			});

			size_t declared = 0;
			for (auto op :
					 llvm::make_range(initializerLists.rbegin(), initializerLists.rend()))
			{
				auto type = mlir::cast<mlir::rlc::ArrayType>(op.getResult().getType());
				if (isTriviallyCopyable(type))
				{
					rewriter.setInsertionPoint(op);
					rewriter.replaceOp(op, rewriteAsInitialization(op, rewriter));
					continue;
				}
				auto declaration = rewriteAsDeclaration(op, rewriter, declared++);
				if (mlir::failed(declaration))
				{
					signalPassFailure();
					return;
				}
				rewriter.replaceOp(op, *declaration);
			}
		}
	};
}	 // namespace mlir::rlc
