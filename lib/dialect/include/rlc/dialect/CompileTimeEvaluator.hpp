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
#include "rlc/dialect/TypeSubstitution.hpp"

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
				llvm::ArrayRef<mlir::Attribute> arguments,
				mlir::Location callLocation);

		// Evaluates expressions outside of compile time functions, where
		// there is no parameter to replace.
		CompileTimeEvaluator(mlir::ModuleOp module, mlir::Location location);

		// Returns what the function returned, a TypeAttr for functions that
		// return types, or nullptr after emitting an error.
		mlir::Attribute run();

		// Runs the operations of region until one of them returns.
		mlir::LogicalResult runRegion(mlir::Region& region);
		// Runs region and returns the value it yields.
		mlir::FailureOr<mlir::Value> runExpression(mlir::Region& region);
		// Runs region and returns the boolean it yields.
		mlir::FailureOr<bool> runCondition(mlir::Region& region);
		// Returns value as written in source code, if it is known at compile
		// time. A parameter of the function is printed as its argument.
		mlir::FailureOr<std::string> print(
				mlir::Value value, mlir::Location location);

		// Stores the value computed for value. When value is a local variable
		// that can be used in type positions, as a type or as an array size,
		// also makes those uses see result.
		void setValue(mlir::Value value, mlir::Attribute result);
		// Returns the type a value of kind type stands for: a type argument, a
		// type parameter, a local variable holding a type or an element of a
		// list of types.
		mlir::FailureOr<mlir::Type> getType(mlir::Value value);
		mlir::FailureOr<bool> getBool(mlir::Value value);
		// Returns the value computed for value, after emitting an error if it
		// is not known at compile time.
		mlir::FailureOr<mlir::Attribute> getAttribute(mlir::Value value);
		void setYielded(mlir::ValueRange values);
		void setReturned(mlir::Attribute result) { returned = result; }
		bool hasReturned() const { return returned.has_value(); }

		// a break or continue statement that was evaluated and has not yet
		// reached its loop
		enum class Jump
		{
			none,
			breakLoop,
			continueLoop
		};
		void setJump(Jump value) { jump = value; }
		// returns the pending jump and clears it
		Jump takeJump()
		{
			auto value = jump;
			jump = Jump::none;
			return value;
		}
		// Computes value, evaluating first the operations it depends on. Used
		// to evaluate expressions outside of compile time functions.
		mlir::FailureOr<mlir::Attribute> evaluateExpression(mlir::Value value);

		// Replaces the parameters of the function by the arguments of the call
		// in type, then evaluates the compile time calls it contains.
		mlir::FailureOr<mlir::Type> instantiate(
				mlir::Type type, mlir::Location location);
		mlir::rlc::ValueTable& getSymbolTable();

		private:
		mlir::LogicalResult unknownValue(mlir::Value value);
		// the location of the operation being evaluated, or of the call
		mlir::Location currentLocation();
		mlir::FailureOr<mlir::Type> evaluateCalls(
				mlir::Type type, mlir::Location location);

		mlir::ModuleOp module;
		CompileTimeFunctionOp fun;
		mlir::Location callLocation;
		TypeSubstitution substitutions;
		llvm::DenseMap<mlir::Value, mlir::Attribute> values;
		llvm::SmallVector<mlir::Value, 1> yielded;
		std::optional<mlir::Attribute> returned;
		Jump jump = Jump::none;
		// the operation being evaluated, errors about its operands point to it
		mlir::Operation* current = nullptr;
		std::unique_ptr<mlir::rlc::ModuleBuilder> builder;
	};

	// Returns the operations of module except the compile time functions.
	// Passes that lower statements run on these only: the bodies of compile
	// time functions are evaluated, unchanged, when templates are instantiated.
	llvm::SmallVector<mlir::Operation*, 4> nonCompileTimeOperations(
			mlir::ModuleOp module);

	// Returns the compile time function of module named name, or nullptr.
	CompileTimeFunctionOp lookUpCompileTimeFunction(
			mlir::ModuleOp module, llvm::StringRef name);

	// Returns the signature of the builtin compile time function name, such as
	// field_types, or nullptr if there is none.
	mlir::FunctionType compileTimeBuiltinSignature(
			mlir::MLIRContext* context, llvm::StringRef name);

	// Returns true if name refers to a builtin compile time function in
	// module, which no function of the program hides.
	bool isCompileTimeBuiltin(mlir::ModuleOp module, llvm::StringRef name);

	// Returns the signature of the compile time function or builtin of module
	// named name, or nullptr.
	mlir::FunctionType lookUpCompileTimeSignature(
			mlir::ModuleOp module, llvm::StringRef name);

	// Evaluates the call name(arguments) of the compile time function of module
	// with that name. Types are passed as TypeAttr, values as the attribute of
	// their constant. The arguments must not depend on template parameters and
	// the body of the function must have been type checked already. On failure
	// emits an error at callLocation and returns nullptr.
	mlir::Attribute evaluateCompileTimeCall(
			mlir::ModuleOp module,
			llvm::StringRef name,
			llvm::ArrayRef<mlir::Attribute> arguments,
			mlir::Location callLocation);

	// Evaluates a call written where a type is expected, such as
	// storage(Int) or grid(Int, 3), and returns the resulting type.
	mlir::Type evaluateCompileTimeTypeCall(
			mlir::ModuleOp module,
			llvm::StringRef name,
			llvm::ArrayRef<mlir::Type> arguments,
			mlir::Location callLocation);

	// Returns true if value stands for a type that is only known at compile
	// time: a type argument, a type parameter of a compile time function, a
	// local of a compile time function holding a type, or an element of a list
	// of types.
	bool isCompileTimeTypeValue(mlir::Value value);

	// whether type is the type of the lists returned by reflection builtins,
	// such as field_types
	bool isCompileTimeList(mlir::Type type);

	// Returns true if call calls a compile time function by name.
	bool isCallToCompileTimeFunction(CallOp call);

	// If reference is a type name passed as argument to a compile time
	// function, as Int in is_number(Int), creates and returns the type
	// expression that replaces it. Returns nullptr otherwise.
	TypeExpressionOp resolveCompileTimeTypeArgument(
			UnresolvedReference reference, ModuleBuilder& builder);

	// Returns true if op is in a template function and mentions its template
	// parameters, so that it can only be evaluated once they are known.
	bool dependsOnTemplateParameters(mlir::Operation* op);

	// Replaces call, which must have been evaluated, by a constant.
	void replaceWithConstant(CompileTimeCallOp call);

	// Evaluates the compile time calls, the types written as calls and the
	// static prints in root, which is a template function that has just been
	// instantiated, and replaces them with their results.
	mlir::LogicalResult evaluateCompileTimeConstructs(mlir::Operation* root);

	// Returns name preceded by "a" or "an", as in "an Int".
	std::string withArticle(llvm::StringRef name);

	// Returns true if kind can be the kind of a parameter or of the result of a
	// compile time function.
	bool isCompileTimeKind(mlir::Type kind);

	// Returns type where every evaluated compile time call has been replaced by
	// its result and every alias by the aliased type.
	mlir::Type removeCompileTimeShugar(mlir::Type type);

	// Returns the operation in the body of fun that cannot be evaluated by the
	// compiler, or nullptr if there is none.
	mlir::Operation* findNonEvaluableOperation(CompileTimeFunctionOp fun);
}	 // namespace mlir::rlc
