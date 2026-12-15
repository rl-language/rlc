#pragma once

#include "rlc/dialect/Operations.hpp"
#include <algorithm>

namespace mlir::rlc
{
	// A temporary view of the typed action DAG. Compute this before lowering
	// removes the child functions. Only individual site IDs live in the IR.
	class ActionResumptions
	{
		ModuleBuilder& builder;
		llvm::DenseMap<mlir::Type, int64_t> frameWidths;
		llvm::DenseMap<ActionStatement, int64_t> siteWidths;

	public:
		explicit ActionResumptions(ModuleBuilder& builder): builder(builder) {}

		// Subaction expansion always yields can child.action(...). The
		// receiver belongs to the precondition region, not the action body.
		static mlir::Value receiver(ActionStatement statement)
		{
			auto& block = statement.getPrecondition().front();
			auto yield = mlir::cast<Yield>(block.getTerminator());
			auto call = yield.getArguments().front().getDefiningOp<CallOp>();
			assert(call && call.getCallee().getDefiningOp<CanOp>());
			return call.getArgOperands().front();
		}

		// Points are one-based in every frame. Include the entire final
		// site, which can itself forward a multi-point child.
		int64_t numResumptionPoints(ActionFunction function)
		{
			auto type = function.getClassType();
			auto found = frameWidths.find(type);
			if (found != frameWidths.end())
				return found->second;

			int64_t count = 0;
			function.walk([&](ActionStatement statement) {
				int64_t point = statement.getResumptionPoint();
				count = std::max(count, point - 1 + siteWidth(statement));
			});
			assert(count > 0);
			return frameWidths[type] = count;
		}

		int64_t siteWidth(ActionStatement statement)
		{
			if (!isSynthetic(statement))
				return 1;
			auto cached = siteWidths.find(statement);
			if (cached != siteWidths.end())
				return cached->second;

			auto type = receiver(statement).getType();
			auto function = builder.getActionOf(type).getDefiningOp<ActionFunction>();
			auto group = statement->getParentOfType<ActionsStatement>();
			// Each frame contributes all its actions. A larger block waits
			// on multiple frames, so it has no single child to propagate.
			if (group.getActions().size() != function.getActions().size())
				return siteWidths[statement] = 1;
			return siteWidths[statement] = numResumptionPoints(function);
		}
	};
}
