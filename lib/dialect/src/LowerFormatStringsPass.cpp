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
#define GEN_PASS_DEF_LOWERFORMATSTRINGSPASS
#include "rlc/dialect/Passes.inc"

	// Once the program is type checked the source text of a format string is
	// no longer needed. The format string becomes an expression block with the
	// same body, which the passes after type checking handle like any other
	// expression made of statements.
	struct LowerFormatStringsPass
			: impl::LowerFormatStringsPassBase<LowerFormatStringsPass>
	{
		using impl::LowerFormatStringsPassBase<
				LowerFormatStringsPass>::LowerFormatStringsPassBase;

		void runOnOperation() override
		{
			llvm::SmallVector<mlir::rlc::FormatStringOp, 4> formatStrings;
			getOperation().walk(
					[&](mlir::rlc::FormatStringOp op) { formatStrings.push_back(op); });

			mlir::IRRewriter rewriter(&getContext());
			for (auto op : formatStrings)
			{
				rewriter.setInsertionPoint(op);
				auto block = rewriter.create<mlir::rlc::ExpressionBlockOp>(
						op.getLoc(), op.getResult().getType());
				block.getBody().takeBody(op.getBody());
				rewriter.replaceOp(op, block.getResult());
			}
		}
	};
}	 // namespace mlir::rlc
