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
#include "ImplicitFunctions.hpp"
#include "llvm/ADT/TypeSwitch.h"
#include "mlir/IR/BuiltinDialect.h"
#include "rlc/dialect/Lifecycle.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/TrivialCopy.hpp"
#include "rlc/dialect/conversion/TypeConverter.h"

namespace mlir::rlc
{
	mlir::rlc::FunctionOp ImplicitFunctions::declareAssign(mlir::Type type)
	{
		auto& rewriter = builder.getRewriter();
		auto& table = builder.getSymbolTable();
		const auto name = builtinOperatorName<AssignOp>();
		rewriter.setInsertionPointToStart(&module.getBodyRegion().front());
		if (auto existing = findLifecycleFunction(table, name, { type, type }))
			return existing.getDefiningOp<FunctionOp>();

		assert(not isCopiedScalar(type));

		const auto declare = [&](mlir::Type source) {
			auto fType = mlir::FunctionType::get(
					rewriter.getContext(),
					{ type, source },
					{ VoidType::get(rewriter.getContext()) });
			auto fun = rewriter.create<FunctionOp>(
					module.getLoc(),
					name,
					fType,
					FunctionInfoAttr::get(rewriter.getContext(), { "self", "other" }),
					true);
			table.add(name, fun);
			withoutBody.emplace_back(fun, &ImplicitFunctions::writeAssign);
			return fun;
		};

		if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
			for (auto field : alternative.getUnderlying())
				declare(field);

		auto fun = declare(type);
		markSynthetic(fun);
		copies.addImplicitCopy(type);
		return fun;
	}

	void ImplicitFunctions::requestAssign(mlir::Type type)
	{
		if (not kinds.assign or not assignRoots.insert(type).second)
			return;
		type.walk([&](mlir::Type subtype) {
			if (!assignTypes.insert(subtype).second or isCopiedScalar(subtype) or
					mlir::isa<OwningPtrType>(subtype) or
					builder.isTemplateType(subtype) or isLiteralType(subtype) or
					mlir::isa<TraitMetaType, mlir::FunctionType, VoidType>(subtype))
				return;

			auto toCall = declareAssign(subtype);
			// the wrappers call it, even if the program does not
			if (builder.isTemplateType(toCall.getType()))
				add(builder.getRewriter().create<TemplateInstantiationOp>(
						toCall.getLoc(),
						mlir::FunctionType::get(
								type.getContext(),
								{ subtype, subtype },
								{ VoidType::get(type.getContext()) }),
						toCall));
		});
	}

	mlir::LogicalResult ImplicitFunctions::lower(ImplicitAssignOp assign)
	{
		auto lhs = assign.getLhs().getType();
		auto rhs = assign.getRhs().getType();
		if (builder.isTemplateType(lhs))
			return mlir::success();

		if (isCopiedScalar(lhs) and isCopiedScalar(rhs) and lhs != rhs)
			return logError(
					assign,
					"Cannot assign " + prettyType(rhs) + " to " + prettyType(lhs) +
							". Cast it instead.");

		requestAssign(lhs);
		builder.getRewriter().setInsertionPoint(assign);
		if (not builder.emitCall(
						assign,
						true,
						builtinOperatorName<AssignOp>(),
						{ assign.getLhs(), assign.getRhs() },
						true,
						false))
			return mlir::failure();
		assign.erase();
		return mlir::success();
	}

	static void emitMemMove(mlir::IRRewriter& rewriter, mlir::rlc::FunctionOp fun)
	{
		auto resType = fun.getArgumentTypes().front();

		auto* block = &fun.getBody().front();
		rewriter.setInsertionPointToEnd(block);
		auto lhs = block->getArgument(0);
		auto rhs = block->getArgument(1);

		rewriter.create<mlir::rlc::MemMove>(fun.getLoc(), lhs, rhs);
	}

	static void emitImplicitAssignArray(
			mlir::rlc::ModuleBuilder& builder, mlir::rlc::FunctionOp fun)
	{
		auto resType = fun.getArgumentTypes().front();
		auto& rewriter = builder.getRewriter();
		auto type = mlir::dyn_cast<mlir::rlc::ArrayType>(resType);

		auto* block = &fun.getBody().front();
		rewriter.setInsertionPointToEnd(block);
		auto lhs = block->getArgument(0);
		auto rhs = block->getArgument(1);

		auto decl = rewriter.create<mlir::rlc::Constant>(fun.getLoc(), int64_t(0));
		auto zero = rewriter.create<mlir::rlc::Constant>(fun.getLoc(), int64_t(0));
		rewriter.create<mlir::rlc::BuiltinAssignOp>(fun.getLoc(), decl, zero);

		rewriter.setInsertionPointAfter(decl);
		auto whileStatemet =
				rewriter.create<mlir::rlc::WhileStatement>(fun.getLoc());
		auto* condition = rewriter.createBlock(
				&whileStatemet.getCondition(), whileStatemet.getCondition().begin());

		rewriter.setInsertionPoint(condition, condition->begin());
		auto arraySize = rewriter.create<mlir::rlc::Constant>(
				fun.getLoc(), int64_t(type.getArraySize()));
		auto comparison =
				rewriter.create<mlir::rlc::LessOp>(fun.getLoc(), decl, arraySize);
		rewriter.create<mlir::rlc::Yield>(
				fun.getLoc(), mlir::ValueRange({ comparison }));

		auto* loop = rewriter.createBlock(
				&whileStatemet.getBody(), whileStatemet.getBody().begin());
		rewriter.setInsertionPoint(loop, loop->begin());

		auto lhsElem =
				rewriter.create<mlir::rlc::ArrayAccess>(fun.getLoc(), lhs, decl);
		auto rhsElem =
				rewriter.create<mlir::rlc::ArrayAccess>(fun.getLoc(), rhs, decl);

		if (auto call = builder.emitCall(
						fun,
						true,
						mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>(),
						mlir::ValueRange({ lhsElem, rhsElem }));
				not call)
			return;

		auto oneConstant =
				rewriter.create<mlir::rlc::Constant>(fun.getLoc(), int64_t(1));
		auto result =
				rewriter.create<mlir::rlc::AddOp>(fun.getLoc(), decl, oneConstant);
		rewriter.create<mlir::rlc::BuiltinAssignOp>(fun.getLoc(), decl, result);

		rewriter.create<mlir::rlc::Yield>(fun.getLoc(), mlir::ValueRange({}));
	}

	// basically emit
	// fun assign(X | Y | Z... arg1, Y arg2):
	//   if not arg1 is Y:
	//     destroy arg1
	//     setActive arg1, Y
	//     casted = upcast Y, arg1
	//     init casted
	//   casted = upcast Y, arg1
	//   arg1 = arg2
	static void emitImplicitAssignAlternativeField(
			mlir::rlc::ModuleBuilder& builder,
			mlir::rlc::FunctionOp fun,
			bool trivial)
	{
		auto resType = fun.getArgumentTypes().front();
		auto& rewriter = builder.getRewriter();
		auto type = mlir::dyn_cast<mlir::rlc::AlternativeType>(resType);
		auto* block = &fun.getBody().front();
		auto toAssignType = block->getArgumentTypes()[1];

		size_t outputResultingIndex = std::distance(
				type.getUnderlying().begin(),
				llvm::find(type.getUnderlying(), toAssignType));

		rewriter.setInsertionPointToEnd(block);

		// If switching members has no lifecycle effects, the incoming value
		// overwrites the entire payload. No temporary or tag check is needed.
		if (trivial)
		{
			fun->setAttr(trivialCopyAttr, rewriter.getUnitAttr());
			auto dest = block->getArgument(0);
			rewriter.create<SetActiveEntryOp>(fun.getLoc(), dest, outputResultingIndex);
			auto payload = rewriter.create<ValueUpcastOp>(
					fun.getLoc(), toAssignType, dest);
			rewriter.create<MemMove>(fun.getLoc(), payload, block->getArgument(1));
			return;
		}

		auto ifStatement = rewriter.create<mlir::rlc::IfStatement>(fun.getLoc());
		auto* condition = rewriter.createBlock(&ifStatement.getCondition());
		rewriter.setInsertionPointToEnd(condition);
		auto isThisField = rewriter.create<mlir::rlc::IsOp>(
				fun.getLoc(), block->getArgument(0), toAssignType);

		auto isItNotThisField =
				rewriter.create<mlir::rlc::NotOp>(fun.getLoc(), isThisField);
		rewriter.create<mlir::rlc::Yield>(
				fun.getLoc(), mlir::ValueRange({ isItNotThisField }));

		auto* trueBranch = rewriter.createBlock(&ifStatement.getTrueBranch());
		rewriter.setInsertionPointToEnd(trueBranch);
		rewriter.create<mlir::rlc::DestroyOp>(fun.getLoc(), block->getArgument(0));
		rewriter.create<mlir::rlc::SetActiveEntryOp>(
				fun.getLoc(), block->getArgument(0), outputResultingIndex);
		if (not isCopiedScalar(toAssignType))
		{
			// the old member was destroyed, initialize the new one where it is,
			// so that the assignment below copies into an initialized value. A
			// temporary initialized and copied here would never be destroyed.
			auto casted = rewriter.create<mlir::rlc::ValueUpcastOp>(
					fun.getLoc(), toAssignType, block->getArgument(0));
			assert(!builder.isTemplateType(casted.getResult().getType()));
			rewriter.create<mlir::rlc::InplaceInitializeOp>(fun.getLoc(), casted);
		}

		rewriter.create<mlir::rlc::Yield>(fun.getLoc());
		auto* elseBranch = rewriter.createBlock(&ifStatement.getElseBranch());
		rewriter.setInsertionPointToEnd(elseBranch);
		rewriter.create<mlir::rlc::Yield>(fun.getLoc());

		rewriter.setInsertionPointToEnd(block);
		auto castedAgain = rewriter.create<mlir::rlc::ValueUpcastOp>(
				fun.getLoc(), toAssignType, block->getArgument(0));

		builder.emitCall(
				fun,
				true,
				mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>(),
				mlir::ValueRange({ castedAgain, block->getArgument(1) }));
	}

	// Iterate on every possible alternative of the right and side, if it is the
	// the current active possibility, dispatch to the other emitted assign
	// operation that handles that in the specific
	static void emitImplicitAssignAlternatve(
			mlir::rlc::ModuleBuilder& builder, mlir::rlc::FunctionOp fun)
	{
		auto resType = fun.getArgumentTypes().front();
		auto& rewriter = builder.getRewriter();
		auto type = mlir::dyn_cast<mlir::rlc::AlternativeType>(resType);

		auto* block = &fun.getBody().front();
		for (auto field : type.getUnderlying())
		{
			rewriter.setInsertionPointToEnd(block);
			auto ifStatement = rewriter.create<mlir::rlc::IfStatement>(fun.getLoc());
			auto* condition = rewriter.createBlock(&ifStatement.getCondition());
			rewriter.setInsertionPointToEnd(condition);
			auto isThisField = rewriter.create<mlir::rlc::IsOp>(
					fun.getLoc(), block->getArgument(1), field);
			rewriter.create<mlir::rlc::Yield>(
					fun.getLoc(), mlir::ValueRange({ isThisField }));

			auto* trueBranch = rewriter.createBlock(&ifStatement.getTrueBranch());
			rewriter.setInsertionPointToEnd(trueBranch);
			auto casted = rewriter.create<mlir::rlc::ValueUpcastOp>(
					fun.getLoc(), field, block->getArgument(1));

			builder.emitCall(
					fun,
					true,
					mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>(),
					mlir::ValueRange({ block->getArgument(0), casted }));
			rewriter.create<mlir::rlc::Yield>(fun.getLoc());

			auto* elseBranch = rewriter.createBlock(&ifStatement.getElseBranch());
			rewriter.setInsertionPointToEnd(elseBranch);
			rewriter.create<mlir::rlc::Yield>(fun.getLoc());
		}
	}

	static void emitImplicitAssignClass(
			mlir::rlc::ModuleBuilder& builder, mlir::rlc::FunctionOp fun)
	{
		auto resType = fun.getArgumentTypes().front();
		auto& rewriter = builder.getRewriter();
		auto type = mlir::dyn_cast<mlir::rlc::ClassType>(resType);

		auto* block = &fun.getBody().front();
		rewriter.setInsertionPointToEnd(block);
		for (auto field : llvm::enumerate(type.getMembers()))
		{
			auto lhs = rewriter.create<mlir::rlc::MemberAccess>(
					fun.getLoc(), block->getArgument(0), field.index());
			auto rhs = rewriter.create<mlir::rlc::MemberAccess>(
					fun.getLoc(), block->getArgument(1), field.index());

			builder.emitCall(
					fun,
					true,
					mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>(),
					mlir::ValueRange({ lhs, rhs }));
		}
	}

	void ImplicitFunctions::writeAssign(FunctionOp fun)
	{
		auto& rewriter = builder.getRewriter();
		auto lhs = fun.getArgumentTypes().front();

		auto* block = rewriter.createBlock(
				&fun.getBody(),
				fun.getBody().begin(),
				fun.getArgumentTypes(),
				{ fun.getLoc(), fun.getLoc() });

		switch (implicitCopyOf(lhs, fun.getType().getInput(1), copies))
		{
			case ImplicitCopy::activateMember:
				emitImplicitAssignAlternativeField(builder, fun, false);
				break;
			case ImplicitCopy::activateMemberBytes:
				emitImplicitAssignAlternativeField(builder, fun, true);
				break;
			case ImplicitCopy::bytes:
				if (mlir::isa<ClassType, AlternativeType>(lhs))
					fun->setAttr(trivialCopyAttr, rewriter.getUnitAttr());
				emitMemMove(builder.getRewriter(), fun);
				break;
			case ImplicitCopy::elements:
				emitImplicitAssignArray(builder, fun);
				break;
			case ImplicitCopy::members:
				emitImplicitAssignClass(builder, fun);
				break;
			case ImplicitCopy::alternative:
				emitImplicitAssignAlternatve(builder, fun);
				break;
		}

		rewriter.setInsertionPointToEnd(block);
		rewriter.create<mlir::rlc::Yield>(fun.getLoc(), mlir::ValueRange({}));
	}

#define GEN_PASS_DEF_EMITIMPLICITASSIGNPASS
#include "rlc/dialect/Passes.inc"

	struct EmitImplicitAssignPass
			: impl::EmitImplicitAssignPassBase<EmitImplicitAssignPass>
	{
		using impl::EmitImplicitAssignPassBase<
				EmitImplicitAssignPass>::EmitImplicitAssignPassBase;

		void runOnOperation() override
		{
			mlir::rlc::ModuleBuilder builder(getOperation());
			ImplicitFunctions functions(builder, getOperation(), { .assign = true });
			functions.addWholeModule();
			if (functions.run().failed())
				signalPassFailure();
		}
	};

}	 // namespace mlir::rlc
