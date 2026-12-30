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
#include "rlc/dialect/conversion/TypeConverter.h"

namespace mlir::rlc
{
	static mlir::Value emitBuiltinZero(
			mlir::IRRewriter& rewriter, mlir::Type t, mlir::Location loc)
	{
		if (auto casted = mlir::dyn_cast<mlir::rlc::IntegerType>(t))
		{
			return rewriter.create<mlir::rlc::Constant>(
					loc,
					casted,
					rewriter.getIntegerAttr(
							rewriter.getIntegerType(casted.getSize()), 0));
		}
		if (mlir::isa<mlir::rlc::FloatType>(t))
		{
			return rewriter.create<mlir::rlc::Constant>(loc, double(0.0));
		}
		if (mlir::isa<mlir::rlc::BoolType>(t))
		{
			return rewriter.create<mlir::rlc::Constant>(loc, bool(false));
		}
		if (mlir::isa<mlir::rlc::OwningPtrType>(t))
		{
			return rewriter.create<mlir::rlc::NullOp>(loc, t);
		}
		t.dump();
		llvm_unreachable("unrechable");
		return nullptr;
	}

	// Whether values of the type only serve to select overloads: the path types
	// made by the compiler, and the classes made only of them, such as a list of
	// the paths of the fields of a class. There is nothing to initialize in them.
	static bool holdsNothing(mlir::Type type)
	{
		auto cls = mlir::dyn_cast<mlir::rlc::ClassType>(type);
		if (not cls)
			return false;
		if (cls.getName() == "Path" or cls.getName() == "PathField" or
				cls.getName() == "PathIndex")
			return true;
		return not cls.getMembers().empty() and
					 llvm::all_of(cls.getMembers(), [](auto member) {
						 return holdsNothing(member.getType());
					 });
	}

	// whether the type needs no init function: there is nothing to initialize,
	// and the program does not define one anyway
	static bool needsNoInit(mlir::rlc::ValueTable& table, mlir::Type type)
	{
		return holdsNothing(type) and
					 not findLifecycleFunction(
							 table,
							 mlir::rlc::builtinOperatorName<mlir::rlc::InitOp>(),
							 { type });
	}

	static void emitBuiltinInits(
			mlir::IRRewriter& rewriter, mlir::rlc::ConstructOp op)
	{
		rewriter.setInsertionPoint(op);
		rewriter.replaceOp(
				op, emitBuiltinZero(rewriter, op.getType(), op.getLoc()));
	}

	mlir::Value ImplicitFunctions::declareInit(mlir::Type type)
	{
		auto& rewriter = builder.getRewriter();
		auto& table = builder.getSymbolTable();
		const auto name = builtinOperatorName<InitOp>();
		if (auto existing = findLifecycleFunction(table, name, { type }))
			return existing;

		assert(not isZeroInitializedScalar(type));
		rewriter.setInsertionPointToStart(&module.getBodyRegion().front());
		auto fun = rewriter.create<FunctionOp>(
				module.getLoc(),
				name,
				mlir::FunctionType::get(rewriter.getContext(), { type }, {}),
				FunctionInfoAttr::get(rewriter.getContext(), { "self" }),
				true);

		markSynthetic(fun);
		table.add(name, fun);
		withoutBody.emplace_back(fun, &ImplicitFunctions::writeInit);
		return fun;
	}

	void ImplicitFunctions::requestInit(mlir::Type type)
	{
		if (not kinds.init or not initRoots.insert(type).second)
			return;
		type.walk([&](mlir::Type subtype) {
			if (initTypes.contains(subtype) or isZeroInitializedScalar(subtype) or
					builder.isTemplateType(subtype) or isLiteralType(subtype) or
					mlir::isa<TraitMetaType, mlir::FunctionType, VoidType>(subtype) or
					needsNoInit(builder.getSymbolTable(), subtype))
				return;
			initTypes[subtype] = declareInit(subtype);
		});
	}

	mlir::Value ImplicitFunctions::initToCall(
			mlir::Type type, mlir::Operation* user)
	{
		requestInit(type);
		builder.getRewriter().setInsertionPoint(user);
		auto toCall = initTypes.lookup(type);
		if (not toCall or not builder.isTemplateType(toCall.getType()))
			return toCall;
		return builder.getRewriter().create<TemplateInstantiationOp>(
				user->getLoc(),
				mlir::FunctionType::get(
						type.getContext(),
						{ type },
						mlir::cast<mlir::FunctionType>(toCall.getType()).getResults()),
				toCall);
	}

	void ImplicitFunctions::lower(ConstructOp op)
	{
		auto& rewriter = builder.getRewriter();
		if (isZeroInitializedScalar(op.getType()))
			return emitBuiltinInits(rewriter, op);
		if (builder.isTemplateType(op.getType()))
			return;

		auto toCall = initToCall(op.getType(), op);
		if (not toCall)
		{
			assert(holdsNothing(op.getType()));
			auto value = rewriter.create<UninitializedConstruct>(
					op.getLoc(), op.getType());
			rewriter.create<MemSetZero>(op.getLoc(), value);
			rewriter.replaceOp(op, value);
			return;
		}
		rewriter.replaceOpWithNewOp<ExplicitConstructOp>(op, toCall);
	}

	void ImplicitFunctions::lower(InplaceInitializeOp op)
	{
		auto& rewriter = builder.getRewriter();
		auto type = op.getValue().getType();
		if (not isZeroInitializedScalar(type) and builder.isTemplateType(type))
			return;

		rewriter.setInsertionPoint(op);
		if (isZeroInitializedScalar(type))
			rewriter.create<BuiltinAssignOp>(
					op.getLoc(),
					op.getValue(),
					emitBuiltinZero(rewriter, type, op.getLoc()));
		else if (auto toCall = initToCall(type, op))
			rewriter.create<CallOp>(
					op.getLoc(), toCall, true, mlir::ValueRange({ op.getValue() }));
		else
		{
			assert(holdsNothing(type));
			rewriter.create<MemSetZero>(op.getLoc(), op.getValue());
		}
		rewriter.eraseOp(op);
	}

	static void initValue(
			mlir::Value lhs, ModuleBuilder& builder, mlir::Location loc)
	{
		mlir::IRRewriter& rewriter = builder.getRewriter();
		if (isZeroInitializedScalar(lhs.getType()))
		{
			auto initialValue = builder.getRewriter().create<mlir::rlc::ConstructOp>(
					loc, lhs.getType());
			auto assign = builder.getRewriter().create<mlir::rlc::BuiltinAssignOp>(
					initialValue.getLoc(), lhs, initialValue);
			emitBuiltinInits(rewriter, initialValue);
			rewriter.setInsertionPointAfter(assign);
			return;
		}

		if (needsNoInit(builder.getSymbolTable(), lhs.getType()))
		{
			rewriter.create<mlir::rlc::MemSetZero>(loc, lhs);
			return;
		}

		auto op = builder.emitCall(
				lhs.getDefiningOp(),
				true,
				builtinOperatorName<mlir::rlc::InitOp>(),
				mlir::ValueRange({ lhs }));
		if (not op)
			abort();
	}

	static void emitClassImplicitInit(
			mlir::rlc::ClassType type,
			mlir::rlc::FunctionOp fun,
			mlir::rlc::ModuleBuilder& builder)
	{
		auto& rewriter = builder.getRewriter();

		for (auto field : llvm::enumerate(type.getMembers()))
		{
			auto lhs = rewriter.create<mlir::rlc::MemberAccess>(
					fun.getLoc(), fun.getBody().front().getArgument(0), field.index());

			initValue(lhs, builder, fun.getLoc());
		}
	}

	static void emitMemSetZero(
			mlir::Type type,
			mlir::rlc::FunctionOp fun,
			mlir::rlc::ModuleBuilder& builder)
	{
		auto& rewriter = builder.getRewriter();

		auto lhs = rewriter.create<mlir::rlc::MemSetZero>(
				fun.getLoc(), fun.getBody().front().getArgument(0));
	}

	static void emitImplicitInitAlternative(
			mlir::rlc::AlternativeType type,
			mlir::rlc::FunctionOp fun,
			mlir::rlc::ModuleBuilder& builder)
	{
		auto& rewriter = builder.getRewriter();
		rewriter.create<mlir::rlc::SetActiveEntryOp>(
				fun.getLoc(),
				fun.getBody().getArgument(0),
				rewriter.getI64IntegerAttr(0));
		auto casted = rewriter.create<mlir::rlc::ValueUpcastOp>(
				fun.getLoc(), type.getUnderlying()[0], fun.getBody().getArgument(0));
		initValue(casted, builder, fun.getLoc());
	}

	static void emitImplicitInitArray(
			mlir::rlc::ArrayType type,
			mlir::rlc::FunctionOp fun,
			mlir::rlc::ModuleBuilder& builder)
	{
		auto& rewriter = builder.getRewriter();

		auto* block = &fun.getBody().front();
		rewriter.setInsertionPointToEnd(block);
		auto lhs = block->getArgument(0);

		auto decl = rewriter.create<mlir::rlc::UninitializedConstruct>(
				fun.getLoc(), mlir::rlc::IntegerType::getInt64(fun.getContext()));
		auto zero = rewriter.create<mlir::rlc::Constant>(fun.getLoc(), int64_t(0));
		rewriter.create<mlir::rlc::BuiltinAssignOp>(fun.getLoc(), decl, zero);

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

		initValue(lhsElem, builder, lhsElem.getLoc());

		auto oneConstant =
				rewriter.create<mlir::rlc::Constant>(fun.getLoc(), int64_t(1));
		auto result =
				rewriter.create<mlir::rlc::AddOp>(fun.getLoc(), decl, oneConstant);
		rewriter.create<mlir::rlc::BuiltinAssignOp>(fun.getLoc(), decl, result);

		rewriter.create<mlir::rlc::Yield>(fun.getLoc(), mlir::ValueRange({}));
		rewriter.setInsertionPointAfter(whileStatemet);
	}

	void ImplicitFunctions::writeInit(FunctionOp fun)
	{
		auto& rewriter = builder.getRewriter();
		auto type = fun.getArgumentTypes().front();
		auto* block = rewriter.createBlock(
				&fun.getBody(), fun.getBody().begin(), { type }, { fun.getLoc() });
		rewriter.setInsertionPointToStart(block);
		switch (implicitInitOf(type))
		{
			case ImplicitInit::zero:
				emitMemSetZero(type, fun, builder);
				break;
			case ImplicitInit::members:
				emitClassImplicitInit(mlir::cast<ClassType>(type), fun, builder);
				break;
			case ImplicitInit::elements:
				emitImplicitInitArray(mlir::cast<ArrayType>(type), fun, builder);
				break;
			case ImplicitInit::firstMember:
				emitImplicitInitAlternative(
						mlir::cast<AlternativeType>(type), fun, builder);
				break;
			case ImplicitInit::none:
				break;
		}

		rewriter.create<Yield>(fun.getLoc(), mlir::ValueRange());
	}

#define GEN_PASS_DEF_EMITIMPLICITINITPASS
#include "rlc/dialect/Passes.inc"
	struct EmitImplicitInitPass
			: impl::EmitImplicitInitPassBase<EmitImplicitInitPass>
	{
		using impl::EmitImplicitInitPassBase<
				EmitImplicitInitPass>::EmitImplicitInitPassBase;

		void runOnOperation() override
		{
			mlir::rlc::ModuleBuilder builder(getOperation());
			ImplicitFunctions functions(builder, getOperation(), { .init = true });
			functions.addWholeModule();
			if (functions.run().failed())
				signalPassFailure();
		}
	};

}	 // namespace mlir::rlc
