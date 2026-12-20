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
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"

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

	mlir::Operation* findEnclosingStatement(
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

#define GEN_PASS_DEF_EXPANDFORMATSTRINGSPASS
#include "rlc/dialect/Passes.inc"

	// The body of a format string declares the string, fills it and yields
	// it. The body is moved right before the statement that holds the format
	// string, and the format string is replaced by the declared string, so
	// that from here on the code is ordinary.
	static mlir::LogicalResult expand(mlir::rlc::FormatStringOp formatString)
	{
		bool inWhileCondition = false;
		auto* statement = findEnclosingStatement(formatString, inWhileCondition);
		if (inWhileCondition)
			return formatString.emitError(
					"format strings cannot be used in the condition of a while "
					"loop, build the string in a variable before the loop");
		if (statement == nullptr)
			return formatString.emitError(
					"format string used outside of a statement");

		auto& body = formatString.getBody().front();
		auto yield = mlir::cast<mlir::rlc::Yield>(body.getTerminator());
		mlir::Value result = yield.getArguments()[0];
		while (&body.front() != yield.getOperation())
			body.front().moveBefore(statement);
		formatString.getResult().replaceAllUsesWith(result);
		formatString.erase();
		return mlir::success();
	}

	struct ExpandFormatStringsPass
			: impl::ExpandFormatStringsPassBase<ExpandFormatStringsPass>
	{
		using impl::ExpandFormatStringsPassBase<
				ExpandFormatStringsPass>::ExpandFormatStringsPassBase;

		void runOnOperation() override
		{
			llvm::SmallVector<mlir::rlc::FormatStringOp, 4> formatStrings;
			getOperation().walk(
					[&](mlir::rlc::FormatStringOp op) { formatStrings.push_back(op); });

			// the walk visits inner format strings first
			for (auto op : formatStrings)
				if (mlir::failed(expand(op)))
				{
					signalPassFailure();
					return;
				}
		}
	};
}	 // namespace mlir::rlc
