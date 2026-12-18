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
#define GEN_PASS_DEF_STRIPCOMPILETIMEFUNCTIONSPASS
#include "rlc/dialect/Passes.inc"

	// Compile time functions have been evaluated during type checking, and
	// every type written as a call to them has been replaced by its result.
	// Nothing after type checking refers to them anymore, and static_print
	// has already printed.
	struct StripCompileTimeFunctionsPass
			: impl::StripCompileTimeFunctionsPassBase<StripCompileTimeFunctionsPass>
	{
		using impl::StripCompileTimeFunctionsPassBase<
				StripCompileTimeFunctionsPass>::StripCompileTimeFunctionsPassBase;

		void runOnOperation() override
		{
			llvm::SmallVector<mlir::rlc::CompileTimeFunctionOp, 4> toErase(
					getOperation().getOps<mlir::rlc::CompileTimeFunctionOp>());
			for (auto fun : toErase)
				fun.erase();

			llvm::SmallVector<mlir::rlc::StaticPrintOp, 4> prints;
			getOperation().walk(
					[&](mlir::rlc::StaticPrintOp print) { prints.push_back(print); });
			for (auto print : prints)
				print.erase();
		}
	};
}	 // namespace mlir::rlc
