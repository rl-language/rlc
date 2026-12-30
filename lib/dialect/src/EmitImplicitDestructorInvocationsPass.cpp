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
#include "mlir/IR/Dominance.h"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Lifecycle.hpp"
#include "rlc/dialect/Lifetimes.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/ReachingDefinitions.hpp"
#include "rlc/dialect/conversion/TypeConverter.h"
#include "rlc/utils/IRange.hpp"

namespace mlir::rlc
{
	static void emitImplicitDestructorAlternativeType(
			mlir::rlc::ModuleBuilder& builder,
			DestructorAnalysis& map,
			mlir::rlc::FunctionOp fun,
			OverloadResolver& resolver)
	{
		auto& rewriter = builder.getRewriter();
		for (auto field : mlir::cast<mlir::rlc::AlternativeType>(
													fun.getBody().getArgument(0).getType())
													.getUnderlying())
		{
			if (not map.requiresDestructor(builder.getSymbolTable(), field))
				continue;

			rewriter.setInsertionPointToEnd(&fun.getBody().front());

			auto ifStatement = rewriter.create<mlir::rlc::IfStatement>(fun.getLoc());
			auto* condition = rewriter.createBlock(&ifStatement.getCondition());
			rewriter.setInsertionPointToEnd(condition);

			auto isThisEntry = rewriter.create<mlir::rlc::IsOp>(
					fun.getLoc(), fun.getBody().front().getArgument(0), field);

			rewriter.create<mlir::rlc::Yield>(
					fun.getLoc(), mlir::ValueRange({ isThisEntry }));

			auto* trueBranch = rewriter.createBlock(&ifStatement.getTrueBranch());
			rewriter.setInsertionPointToEnd(trueBranch);

			auto casted = rewriter.create<mlir::rlc::ValueUpcastOp>(
					fun.getLoc(), field, fun.getBody().getArgument(0));

			auto subFunction = resolver.instantiateOverload(
					rewriter, true, fun.getLoc(), "drop", mlir::ValueRange({ casted }));
			rewriter.create<mlir::rlc::CallOp>(
					fun.getLoc(), subFunction, true, mlir::ValueRange({ casted }));

			rewriter.create<mlir::rlc::Yield>(fun.getLoc());

			auto* falseBranch = rewriter.createBlock(&ifStatement.getElseBranch());
			rewriter.setInsertionPointToEnd(falseBranch);
			rewriter.create<mlir::rlc::Yield>(fun.getLoc());
		}
		rewriter.setInsertionPointToEnd(&fun.getBody().front());
	}

	void ImplicitFunctions::writeDrop(FunctionOp fun)
	{
		auto& rewriter = builder.getRewriter();
		auto& table = builder.getSymbolTable();
		OverloadResolver resolver(table);

		auto type = fun.getFunctionType().getInput(0);
		auto* body = rewriter.createBlock(
				&fun.getBody(),
				fun.getBody().begin(),
				fun.getType().getInputs(),
				{ fun.getLoc() });
		rewriter.setInsertionPointToStart(body);
		if (auto casted = mlir::dyn_cast<ClassType>(type))
		{
			for (auto field : llvm::enumerate(casted.getMembers()))
			{
				auto fieldType = field.value().getType();
				if (not destructors.requiresDestructor(table, fieldType))
					continue;

				auto access = rewriter.create<MemberAccess>(
						module.getLoc(), body->getArgument(0), field.index());
				auto subFunction = resolver.instantiateOverload(
						rewriter, true, module.getLoc(), "drop", { fieldType });
				rewriter.create<CallOp>(
						module.getLoc(), subFunction, true, mlir::ValueRange({ access }));
			}
		}
		else if (auto casted = mlir::dyn_cast<ArrayType>(type))
		{
			auto subFunction = resolver.instantiateOverload(
					rewriter, true, module.getLoc(), "drop", { casted.getUnderlying() });
			rewriter.create<ArrayCallOp>(
					module.getLoc(),
					subFunction,
					mlir::ValueRange({ body->getArgument(0) }));
		}
		else if (mlir::isa<AlternativeType>(type))
			emitImplicitDestructorAlternativeType(
					builder, destructors, fun, resolver);

		rewriter.create<Yield>(fun.getLoc());
	}

	void ImplicitFunctions::requestDrop(mlir::Type type)
	{
		if (not kinds.drop or not dropRoots.insert(type).second)
			return;
		auto& rewriter = builder.getRewriter();
		auto& table = builder.getSymbolTable();
		type.walk([&](mlir::Type subtype) {
			if (not dropTypes.insert(subtype).second or
					not destructors.requiresDestructor(table, subtype) or
					builder.isTemplateType(subtype) or
					findLifecycleFunction(table, "drop", { subtype }))
				return;

			rewriter.setInsertionPointToStart(&module.getBodyRegion().front());
			auto fun = rewriter.create<FunctionOp>(
					module.getLoc(),
					"drop",
					mlir::FunctionType::get(rewriter.getContext(), { subtype }, {}),
					FunctionInfoAttr::get(rewriter.getContext(), { "self" }),
					true);
			table.add("drop", fun);
			withoutBody.emplace_back(fun, &ImplicitFunctions::writeDrop);
		});
	}

	mlir::LogicalResult lowerDestructors(
			DestructorAnalysis& requireDestructor,
			mlir::rlc::ModuleBuilder& builder,
			mlir::Operation* op)
	{
		mlir::rlc::OverloadResolver resolver(builder.getSymbolTable());
		llvm::SmallVector<mlir::rlc::DestroyOp, 2> toReplace;
		op->walk([&](mlir::rlc::DestroyOp destroyOp) {
			toReplace.push_back(destroyOp);
		});

		for (auto destroyOp : toReplace)
		{
			builder.getRewriter().setInsertionPoint(destroyOp);
			if (not requireDestructor.requiresDestructor(
							builder.getSymbolTable(), destroyOp.getOperand().getType()))
			{
				builder.getRewriter().eraseOp(destroyOp);
				continue;
			}

			auto function = resolver.instantiateOverload(
					builder.getRewriter(),
					true,
					destroyOp.getLoc(),
					"drop",
					mlir::TypeRange({ destroyOp.getOperand().getType() }));
			if (not function)
			{
				// known once the template is instantiated
				if (builder.isTemplateType(destroyOp.getOperand().getType()))
					continue;
				// ImplicitFunctions declares one for every type that needs it
				return destroyOp.emitError(
									 "internal error: no drop function was declared for ")
							 << prettyType(destroyOp.getOperand().getType());
			}
			builder.getRewriter().replaceOpWithNewOp<mlir::rlc::CallOp>(
					destroyOp,
					function,
					true,
					mlir::ValueRange({ destroyOp.getOperand() }));
		}
		return mlir::success();
	}

#define GEN_PASS_DEF_LOWERDESTRUCTORSPASS
#include "rlc/dialect/Passes.inc"
	struct LowerDestructorsPass
			: impl::LowerDestructorsPassBase<LowerDestructorsPass>
	{
		using impl::LowerDestructorsPassBase<
				LowerDestructorsPass>::LowerDestructorsPassBase;

		void runOnOperation() override
		{
			DestructorAnalysis requireDestructor;
			mlir::rlc::ModuleBuilder builder(getOperation());
			for (auto* op : mlir::rlc::nonCompileTimeOperations(getOperation()))
				if (lowerDestructors(requireDestructor, builder, op).failed())
					return signalPassFailure();
		}
	};

#define GEN_PASS_DEF_EMITIMPLICITDESTRUCTORSPASS
#include "rlc/dialect/Passes.inc"
	struct EmitImplictDestructorsPass
			: impl::EmitImplicitDestructorsPassBase<EmitImplictDestructorsPass>
	{
		using impl::EmitImplicitDestructorsPassBase<
				EmitImplictDestructorsPass>::EmitImplicitDestructorsPassBase;

		void runOnOperation() override
		{
			mlir::rlc::ModuleBuilder builder(getOperation());
			ImplicitFunctions functions(builder, getOperation(), { .drop = true });
			functions.addWholeModule();
			if (functions.run().failed())
				signalPassFailure();
		}
	};

	// sets the rewriter insertion point to be at the location where destructor
	// invocations must be inserted, for yields it is the block inside the yeild,
	// for actions it is just before the action
	static mlir::Operation* setRewriterToInsertionPoint(
			mlir::IRRewriter& rewriter, mlir::Operation* op)
	{
		auto casted = mlir::dyn_cast<mlir::rlc::Yield>(op);
		if (casted)
		{
			if (casted.getOnEnd().empty())
			{
				rewriter.createBlock(&casted.getOnEnd(), casted.getOnEnd().begin());
				rewriter.create<mlir::rlc::Yield>(
						casted.getLoc(), mlir::ValueRange({}));
			}
			return casted.getOnEnd().front().getTerminator();
		}

		return op;
	}

#define GEN_PASS_DEF_EMITIMPLICITDESTRUCTORINVOCATIONSPASS
#include "rlc/dialect/Passes.inc"
	struct EmitImplictDestructoInvocationsPass
			: impl::EmitImplicitDestructorInvocationsPassBase<
						EmitImplictDestructoInvocationsPass>
	{
		using impl::EmitImplicitDestructorInvocationsPassBase<
				EmitImplictDestructoInvocationsPass>::
				EmitImplicitDestructorInvocationsPassBase;

		void runOfFunction(mlir::rlc::ModuleBuilder& builder, mlir::Operation* fun)
		{
			mlir::IRRewriter& rewriter = builder.getRewriter();

			DestructorAnalysis requireDestructor;
			LifetimeAnalysis lifetimes(
					fun, builder.getSymbolTable(), requireDestructor);

			llvm::SmallVector<std::pair<mlir::Value, mlir::Operation*>>
					valueDestructionPairs;
			for (auto end : lifetimes.getEnds())
				valueDestructionPairs.push_back(std::make_pair(
						end.value, setRewriterToInsertionPoint(rewriter, end.point)));

			for (auto& pair : valueDestructionPairs)
			{
				rewriter.setInsertionPoint(pair.second);
				rewriter.create<mlir::rlc::DestroyOp>(
						pair.second->getLoc(), pair.first);
			}
		}

		void runOnOperation() override
		{
			mlir::rlc::ModuleBuilder builder(getOperation());
			for (auto fun : getOperation().getOps<mlir::rlc::FunctionOp>())
				runOfFunction(builder, fun);

			for (auto fun : getOperation().getOps<mlir::rlc::ActionFunction>())
				runOfFunction(builder, fun);
		}
	};

#define GEN_PASS_DEF_TESTREACHINGDEFINITIONSPASS
#include "rlc/dialect/Passes.inc"
	struct TestReachingDefinitionsPass
			: impl::TestReachingDefinitionsPassBase<TestReachingDefinitionsPass>
	{
		using impl::TestReachingDefinitionsPassBase<
				TestReachingDefinitionsPass>::TestReachingDefinitionsPassBase;

		void runOnFunction(mlir::Operation* op)
		{
			ReachingDefinitions analysis(op);
			op->walk([&](mlir::rlc::DeclarationStatement stm) {
				op->walk([&](mlir::Operation* inner) {
					if (analysis.reachesOperation(stm, inner))
					{
						inner->setAttr(
								stm.getSymName(),
								mlir::StringAttr::get(inner->getContext(), "true"));
					}
				});
			});

			int i = 0;

			op->walk([&](mlir::rlc::CallOp stm) {
				if (stm.getNumResults() == 0)
					return;
				op->walk([&](mlir::Operation* inner) {
					if (analysis.reachesOperation(stm.getResult(0), inner))
					{
						inner->setAttr(
								("call_n" + llvm::Twine(i)).str(),
								mlir::StringAttr::get(inner->getContext(), "true"));
					}
				});
				i++;
			});
		}

		void runOnOperation() override
		{
			for (auto op : getOperation().getOps<mlir::rlc::FunctionOp>())
				runOnFunction(op);
			for (auto op : getOperation().getOps<mlir::rlc::ActionFunction>())
				runOnFunction(op);
		}
	};
}	 // namespace mlir::rlc
