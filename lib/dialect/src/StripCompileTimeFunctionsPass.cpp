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
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"

namespace mlir::rlc
{
#define GEN_PASS_DEF_STRIPCOMPILETIMEFUNCTIONSPASS
#include "rlc/dialect/Passes.inc"

	// Runs twice. After type checking it replaces the evaluated compile time
	// calls with constants and erases static prints and type arguments, except
	// in template functions, where they depend on the template parameters and
	// are evaluated when templates are instantiated, and erases the classes
	// that hold types, and template action functions. Once templates have been
	// instantiated it erases the compile time functions too.
	struct StripCompileTimeFunctionsPass
			: impl::StripCompileTimeFunctionsPassBase<StripCompileTimeFunctionsPass>
	{
		using impl::StripCompileTimeFunctionsPassBase<
				StripCompileTimeFunctionsPass>::StripCompileTimeFunctionsPassBase;

		bool mustKeep(mlir::Operation* op)
		{
			if (after_templates)
				return false;
			auto fun = op->getParentOfType<mlir::rlc::FunctionOp>();
			return fun and fun.isTemplate().succeeded();
		}

		template<typename Op>
		llvm::SmallVector<Op, 4> collect()
		{
			llvm::SmallVector<Op, 4> found;
			getOperation().walk([&](Op op) {
				if (not mustKeep(op) and
						not op->template getParentOfType<CompileTimeFunctionOp>())
					found.push_back(op);
			});
			return found;
		}

		// What runs are the copies of template action functions. The declaration
		// of their frame stays, as those of template classes.
		void eraseActionTemplates()
		{
			llvm::SmallVector<mlir::Operation*, 4> erased;
			for (auto& op : *getOperation().getBody())
				if (mlir::isa<mlir::rlc::ActionTemplate, mlir::rlc::ActionInstance>(op))
					erased.push_back(&op);
			for (auto* op : erased)
				op->erase();
		}

		void runOnOperation() override
		{
			if (not after_templates)
				eraseActionTemplates();

			for (auto print : collect<mlir::rlc::StaticPrintOp>())
				print.erase();

			auto calls = collect<mlir::rlc::CompileTimeCallOp>();
			for (auto call : llvm::reverse(calls))
			{
				if (mlir::rlc::dependsOnFieldLoop(call))
					continue;
				if (not call.getValueAttr() and not mlir::isa<TypeType>(call.getResult().getType()))
				{
					call.emitError("compile time call was not evaluated");
					return signalPassFailure();
				}
				mlir::rlc::replaceWithConstant(call);
			}

			for (auto expression : collect<mlir::rlc::TypeExpressionOp>())
				if (expression.getResult().use_empty())
					expression.erase();

			if (not after_templates)
			{
				// classes holding types exist only while compile time functions are
				// evaluated, the instances of them never reach run time code
				llvm::SmallVector<mlir::Operation*, 4> compileTimeTypes;
				for (auto& op : getOperation().getBody()->getOperations())
				{
					auto cls = mlir::dyn_cast<mlir::rlc::ClassDeclaration>(op);
					auto alias = mlir::dyn_cast<mlir::rlc::TypeAliasOp>(op);
					if ((cls and
							 mlir::rlc::isCompileTimeOnlyType(cls.getResult().getType())) or
							(alias and mlir::rlc::isCompileTimeOnlyType(alias.getAliased())))
						compileTimeTypes.push_back(&op);
				}
				for (auto* op : compileTimeTypes)
					op->erase();
				return;
			}

			llvm::SmallVector<mlir::rlc::CompileTimeFunctionOp, 4> toErase(
					getOperation().getOps<mlir::rlc::CompileTimeFunctionOp>());
			for (auto fun : toErase)
				fun.erase();
		}
	};
}	 // namespace mlir::rlc
