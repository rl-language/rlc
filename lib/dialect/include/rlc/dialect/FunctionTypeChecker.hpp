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
#pragma once

#include "llvm/ADT/DenseMap.h"
#include "mlir/IR/Operation.h"
#include "mlir/Support/LogicalResult.h"

namespace mlir::rlc
{
	class ModuleBuilder;

	// Type checks the body of one function or compile time function at a time,
	// once its signature is resolved. Each function is checked at most once:
	// asking again returns the first answer. Asking for a function while it is
	// being checked, which happens when its checking needs itself, is reported
	// as an error.
	class FunctionTypeChecker
	{
		public:
		explicit FunctionTypeChecker(ModuleBuilder& builder): builder(&builder) {}

		// fun must be a FunctionOp or a CompileTimeFunctionOp
		mlir::LogicalResult check(mlir::Operation* fun);

		bool isChecked(mlir::Operation* fun) const
		{
			auto found = states.find(fun);
			return found != states.end() and found->second == State::checked;
		}

		private:
		enum class State
		{
			inProgress,
			checked,
			failed
		};

		ModuleBuilder* builder;
		llvm::DenseMap<mlir::Operation*, State> states;
	};

	// Reports a function named can_f with the arguments of a function f that has
	// a precondition.
	mlir::LogicalResult checkPreconditionNames(mlir::ModuleOp op);
}	 // namespace mlir::rlc
