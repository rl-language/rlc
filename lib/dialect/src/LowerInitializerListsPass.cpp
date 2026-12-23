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

	// Lists of other values become an expression block where the list is. The
	// block declares the array, initializes it, assigns the elements one by one,
	// so that they are copied by their assign functions, and yields it. The
	// result owns the array, as the result of a call does, and the temporaries
	// of the elements are destroyed at the end of the block, once copied.
	static mlir::Value rewriteAsBlock(
			mlir::rlc::InitializerListOp initializerList,
			mlir::IRRewriter& rewriter,
			size_t index)
	{
		auto location = initializerList.getLoc();
		auto type = initializerList.getResult().getType();
		rewriter.setInsertionPoint(initializerList);
		auto block =
				rewriter.create<mlir::rlc::ExpressionBlockOp>(location, type);
		auto* blockBody = rewriter.createBlock(&block.getBody());

		auto declaration = rewriter.create<mlir::rlc::DeclarationStatement>(
				location, type, ("$list_" + llvm::Twine(index)).str());
		rewriter.createBlock(&declaration.getBody());
		auto construct = rewriter.create<mlir::rlc::ConstructOp>(location, type);
		rewriter.create<mlir::rlc::Yield>(
				location, mlir::ValueRange({ construct }));

		auto& body = initializerList.getBody().front();
		auto yield = mlir::cast<mlir::rlc::Yield>(body.getTerminator());
		while (&body.front() != yield.getOperation())
			body.front().moveBefore(blockBody, blockBody->end());

		for (auto [i, element] : llvm::enumerate(yield.getArguments()))
		{
			rewriter.setInsertionPointToEnd(blockBody);
			auto statementOp =
					rewriter.create<mlir::rlc::ExpressionStatement>(location);
			rewriter.createBlock(&statementOp.getBody());
			auto constant = rewriter.create<mlir::rlc::Constant>(
					location, static_cast<int64_t>(i));
			auto member = rewriter.create<mlir::rlc::ArrayAccess>(
					location, declaration, constant);
			rewriter.create<mlir::rlc::AssignOp>(location, member, element);
			rewriter.create<mlir::rlc::Yield>(location);
		}
		rewriter.setInsertionPointToEnd(blockBody);
		rewriter.create<mlir::rlc::Yield>(
				location, mlir::ValueRange({ declaration }));
		return block.getResult();
	}

	// Lists of constants were folded into one constant, which becomes a read
	// only global. Whoever does more than reading an element or copying it needs
	// an array of its own, since it can write to it: a variable, a returned value
	// or an argument, which is passed by reference.
	static void copyWhereWritable(
			mlir::rlc::Constant constant, mlir::IRRewriter& rewriter)
	{
		llvm::SmallVector<mlir::OpOperand*, 4> uses;
		for (auto& use : constant.getResult().getUses())
		{
			if (mlir::isa<mlir::rlc::ArrayAccess>(use.getOwner()))
				continue;
			if (mlir::isa<mlir::rlc::AssignOp>(use.getOwner()) and
					use.getOperandNumber() == 1)
				continue;
			uses.push_back(&use);
		}

		for (auto* use : uses)
		{
			rewriter.setInsertionPoint(use->getOwner());
			auto copy = rewriter.create<mlir::rlc::UninitializedConstruct>(
					constant.getLoc(), constant.getType());
			rewriter.create<mlir::rlc::AssignOp>(
					constant.getLoc(), copy, constant.getResult());
			use->set(copy);
		}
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
				rewriter.replaceOp(op, rewriteAsBlock(op, rewriter, declared++));
			}

			llvm::SmallVector<mlir::rlc::Constant, 4> constants;
			getOperation().walk([&](mlir::rlc::Constant constant) {
				if (mlir::isa<mlir::rlc::ArrayType>(constant.getType()))
					constants.push_back(constant);
			});
			for (auto constant : constants)
				copyWhereWritable(constant, rewriter);
		}
	};
}	 // namespace mlir::rlc
