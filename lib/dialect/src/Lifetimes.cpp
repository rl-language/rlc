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
#include "rlc/dialect/Lifetimes.hpp"

#include "mlir/IR/Dominance.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/ReachingDefinitions.hpp"

namespace mlir::rlc
{
	static void discoverAllEndOfLifeTimeInRegion(
			mlir::Value value,
			mlir::Region& region,
			llvm::SmallVector<mlir::Operation*, 2>& out)
	{
		mlir::DominanceInfo dominance;
		// we must emit the destructor before any yield, if the yield is not
		// returning the value. If it returning the value, it is up to the caller to
		// clean up
		for (auto yield : region.getOps<mlir::rlc::Yield>())
		{
			if (not dominance.properlyDominates(value.getDefiningOp(), yield))
				continue;

			if (not llvm::is_contained(yield.getArguments(), value))
				out.push_back(yield);
		}

		// recurr on all return statements, since the control flow actually ends at
		// the yield of the return.
		region.walk([&](mlir::rlc::ReturnStatement returnOp) {
			discoverAllEndOfLifeTimeInRegion(value, returnOp.getRegion(), out);
		});

		// annotate breaks and continues too, making sure not to visit those of
		// inner loops
		region.walk<mlir::WalkOrder::PreOrder>([&](mlir::Operation* current) {
			if (auto continueOp =
							mlir::dyn_cast<mlir::rlc::ContinueStatement>(current))
			{
				discoverAllEndOfLifeTimeInRegion(value, continueOp.getRegion(), out);
				return mlir::WalkResult::advance();
			}
			if (auto breakOp = mlir::dyn_cast<mlir::rlc::BreakStatement>(current))
			{
				discoverAllEndOfLifeTimeInRegion(value, breakOp.getRegion(), out);
				return mlir::WalkResult::advance();
			}
			// the interpreter runs for loops as they are, while compiled code has
			// turned them into while statements by now
			if (mlir::isa<mlir::rlc::WhileStatement, mlir::rlc::ForLoopStatement>(
							current))
				return mlir::WalkResult::skip();
			return mlir::WalkResult::advance();
		});

		region.walk([&](mlir::rlc::ActionStatement actionStm) {
			out.push_back(actionStm);
		});

		region.walk([&](mlir::rlc::ActionsStatement actionStm) {
			out.push_back(actionStm);
		});

		region.walk([&](mlir::rlc::SubActionStatement actionStm) {
			out.push_back(actionStm);
		});
	}

	LifetimeAnalysis::LifetimeAnalysis(
			mlir::Operation* function,
			ValueTable& table,
			DestructorAnalysis& destructors)
	{
		function->walk([&](mlir::Operation* op) {
			auto casted = mlir::dyn_cast<mlir::rlc::DeclarationStatement>(op);
			if (not casted or casted.isReference())
				return;
			for (mlir::Value result : op->getResults())
				if (destructors.requiresDestructor(table, result.getType()))
					owned.push_back(result);
		});
		function->walk([&](mlir::rlc::CallOp op) {
			if (op.getNumResults() == 0 or
					mlir::isa<mlir::rlc::ReferenceType>(op.getCalleeType().getResult(0)))
				return;
			for (mlir::Value result : op->getResults())
				if (destructors.requiresDestructor(table, result.getType()))
					owned.push_back(result);
		});
		// the value an expression block yields is not destroyed in its body,
		// it is a temporary of the enclosing expression, as the result of a
		// call
		function->walk([&](mlir::rlc::ExpressionBlockOp op) {
			if (destructors.requiresDestructor(table, op.getType()))
				owned.push_back(op.getResult());
		});

		mlir::rlc::ReachingDefinitions analysis(function);
		for (auto value : owned)
		{
			llvm::SmallVector<mlir::Operation*, 2> points;
			auto* parentScope = value.getDefiningOp()->getParentRegion();
			discoverAllEndOfLifeTimeInRegion(value, *parentScope, points);
			for (auto* point : points)
				if (analysis.reachesOperation(value, point))
					ends.push_back({ value, point });
		}
	}
}	 // namespace mlir::rlc
