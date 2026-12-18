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

#include <memory>
#include <optional>
#include <string>

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/StringRef.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Location.h"
#include "mlir/IR/Types.h"
#include "mlir/IR/Value.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/SymbolTable.h"

namespace mlir::rlc
{
	// Executes the body of a compile time function for one call. Each operation
	// of the body implements CompileTimeEvaluable and uses this class to read
	// its operands, store its result and run its regions.
	class CompileTimeEvaluator
	{
		public:
		CompileTimeEvaluator(
				mlir::ModuleOp module,
				CompileTimeFunctionOp fun,
				llvm::ArrayRef<mlir::Type> arguments,
				mlir::Location callLocation);

		// Evaluates expressions outside of compile time functions, where
		// there is no parameter to replace.
		CompileTimeEvaluator(mlir::ModuleOp module, mlir::Location location);

		// Returns the type returned by the function, or nullptr after emitting
		// an error.
		mlir::Type run();

		// Runs the operations of region until one of them returns a type.
		mlir::LogicalResult runRegion(mlir::Region& region);
		// Runs region and returns the value it yields.
		mlir::FailureOr<mlir::Value> runExpression(mlir::Region& region);
		// Runs region and returns the boolean it yields.
		mlir::FailureOr<bool> runCondition(mlir::Region& region);
		// Returns value as written in source code, if it is known at compile
		// time. A parameter of the function is printed as its argument.
		mlir::FailureOr<std::string> print(
				mlir::Value value, mlir::Location location);

		void setValue(mlir::Value value, mlir::Attribute result);
		mlir::FailureOr<bool> getBool(mlir::Value value);
		void setYielded(mlir::ValueRange values);
		void setReturned(mlir::Type type) { returned = type; }

		// Replaces the parameters of the function by the arguments of the call
		// in type, then evaluates the compile time calls it contains.
		mlir::FailureOr<mlir::Type> instantiate(
				mlir::Type type, mlir::Location location);
		mlir::rlc::ValueTable& getSymbolTable();

		private:
		mlir::FailureOr<mlir::Type> evaluateCalls(
				mlir::Type type, mlir::Location location);

		mlir::ModuleOp module;
		CompileTimeFunctionOp fun;
		mlir::Location callLocation;
		llvm::DenseMap<mlir::Type, mlir::Type> substitutions;
		llvm::DenseMap<mlir::Value, mlir::Attribute> values;
		llvm::SmallVector<mlir::Value, 1> yielded;
		std::optional<mlir::Type> returned;
		std::unique_ptr<mlir::rlc::ModuleBuilder> builder;
	};

	// Evaluates the call name(arguments) of the compile time function of module
	// with that name. The arguments must not depend on template parameters and
	// the body of the function must have been type checked already. On failure
	// emits an error at callLocation and returns nullptr.
	mlir::Type evaluateCompileTimeCall(
			mlir::ModuleOp module,
			llvm::StringRef name,
			llvm::ArrayRef<mlir::Type> arguments,
			mlir::Location callLocation);

	// Returns type where every evaluated compile time call has been replaced by
	// its result and every alias by the aliased type.
	mlir::Type removeCompileTimeShugar(mlir::Type type);

	// Returns the operation in the body of fun that cannot be evaluated by the
	// compiler, or nullptr if there is none.
	mlir::Operation* findNonEvaluableOperation(CompileTimeFunctionOp fun);
}	 // namespace mlir::rlc
