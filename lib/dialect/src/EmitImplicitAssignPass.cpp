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
#include "rlc/dialect/Lifecycle.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/TrivialCopy.hpp"
#include "rlc/dialect/conversion/TypeConverter.h"

namespace mlir::rlc
{
	static mlir::rlc::FunctionOp declareImplicitAssign(
			mlir::IRRewriter& rewriter,
			mlir::rlc::ValueTable& table,
			mlir::ModuleOp op,
			mlir::Type type)
	{
		rewriter.setInsertionPointToStart(&op.getBodyRegion().front());
		if (auto existing = findLifecycleFunction(
						table,
						mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>(),
						{ type, type }))
			return existing.getDefiningOp<mlir::rlc::FunctionOp>();

		assert(not isCopiedScalar(type));

		if (auto alternative = mlir::dyn_cast<mlir::rlc::AlternativeType>(type))
		{
			for (auto field : alternative.getUnderlying())
			{
				auto fType = mlir::FunctionType::get(
						op.getContext(),
						{ type, field },
						{ mlir::rlc::VoidType::get(rewriter.getContext()) });
				auto fun = rewriter.create<mlir::rlc::FunctionOp>(
						op.getLoc(),
						mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>(),
						fType,
						mlir::rlc::FunctionInfoAttr::get(
								fType.getContext(), { "self", "other" }),
						true);

				table.add(mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>(), fun);
			}
		}

		auto fType = mlir::FunctionType::get(
				op.getContext(),
				{ type, type },
				{ mlir::rlc::VoidType::get(rewriter.getContext()) });

		auto fun = rewriter.create<mlir::rlc::FunctionOp>(
				op.getLoc(),
				mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>(),
				fType,
				mlir::rlc::FunctionInfoAttr::get(
						fType.getContext(), { "self", "other" }),
				true);

		markSynthetic(fun);
		table.add(mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>(), fun);
		return fun;
	}

	static mlir::LogicalResult declareImplicitAssigns(
			mlir::ModuleOp op, mlir::rlc::ModuleBuilder& builder)
	{
		llvm::SmallVector<mlir::rlc::ImplicitAssignOp, 2> ops;
		llvm::SmallVector<mlir::Type, 2> types;
		// compile time functions assign values when they are evaluated
		llvm::SmallVector<mlir::Type, 2> aliased;
		op.walk([&](mlir::Operation* current) {
			if (auto alias = mlir::dyn_cast<mlir::rlc::TypeAliasOp>(current))
				aliased.push_back(alias.getAliased());
			auto assign = mlir::dyn_cast<mlir::rlc::ImplicitAssignOp>(current);
			if (not assign or
					assign->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
				return;
			ops.push_back(assign);
			types.push_back(assign.getLhs().getType());
		});
		llvm::append_range(types, aliased);
		for (auto declaration : op.getOps<mlir::rlc::ClassDeclaration>())
			types.push_back(declaration.getType());
		for (auto action : op.getOps<mlir::rlc::ActionFunction>())
			types.push_back(action.getClassType());

		llvm::DenseSet<mlir::Type> roots;
		llvm::DenseSet<mlir::Type> visited;
		for (auto type : types)
		{
			// many operations have the same type, and walking it is slow
			if (not roots.insert(type).second)
				continue;
			const auto emitAllNeedSubtypes = [&](mlir::Type subtype) {
				if (!visited.insert(subtype).second or isCopiedScalar(subtype) or
						mlir::isa<mlir::rlc::OwningPtrType>(subtype) or
						builder.isTemplateType(subtype) or
						mlir::rlc::isLiteralType(subtype) or
						mlir::isa<mlir::rlc::TraitMetaType, mlir::FunctionType>(subtype) or
						mlir::isa<mlir::rlc::VoidType>(subtype))
					return;

				auto toCall = declareImplicitAssign(
						builder.getRewriter(), builder.getSymbolTable(), op, subtype);
				if (builder.isTemplateType(toCall.getType()))
					builder.getRewriter().create<mlir::rlc::TemplateInstantiationOp>(
							toCall.getLoc(),
							mlir::FunctionType::get(
									type.getContext(),
									{ subtype, subtype },
									{ mlir::rlc::VoidType::get(type.getContext()) }),
							toCall);
			};

			type.walk(emitAllNeedSubtypes);
			emitAllNeedSubtypes(type);
		}

		// emits the the root tyes and drops the points where they are used in favor
		// of the new function
		for (auto assign : ops)
		{
			assert(assign.getLhs().getType() != nullptr);
			assert(assign.getRhs().getType() != nullptr);
			if (builder.isTemplateType(assign.getLhs().getType()))
				continue;

			if (isCopiedScalar(assign.getLhs().getType()) and
					isCopiedScalar(assign.getRhs().getType()) and
					assign.getLhs().getType() != assign.getRhs().getType())
			{
				return logError(
						assign,
						"Cannot assign " +
								mlir::rlc::prettyType(assign.getRhs().getType()) + " to " +
								mlir::rlc::prettyType(assign.getLhs().getType()) +
								". Cast it instead.");
			}

			builder.getRewriter().setInsertionPoint(assign);
			auto* result = builder.emitCall(
					assign,
					true,
					mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>(),
					{ assign.getLhs(), assign.getRhs() },
					true,
					false);
			if (!result)
				return mlir::failure();
			assign.erase();
		}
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

	static void emitImplicitAssign(
			mlir::rlc::ModuleBuilder& builder,
			mlir::rlc::FunctionOp fun,
			TrivialCopyAnalysis& copies)
	{
		auto& rewriter = builder.getRewriter();
		if (not fun.getBody().empty())
			return;
		if (fun.getType().getNumInputs() != 2)
			return;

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

	static void emitImplicitAssigments(
			mlir::ModuleOp op, mlir::rlc::ModuleBuilder& builder)
	{
		mlir::IRRewriter& rewriter = builder.getRewriter();

		TrivialCopyAnalysis copies(builder);
		for (auto decl : builder.getSymbolTable().get(
						 mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>()))
			emitImplicitAssign(builder, decl.getDefiningOp<FunctionOp>(), copies);
	}

	mlir::LogicalResult emitImplicitAssign(
			mlir::ModuleOp op, mlir::rlc::ModuleBuilder& builder)
	{
		if (declareImplicitAssigns(op, builder).failed())
			return mlir::failure();
		emitImplicitAssigments(op, builder);
		return mlir::success();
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
			if (emitImplicitAssign(getOperation(), builder).failed())
				signalPassFailure();
		}
	};

}	 // namespace mlir::rlc
