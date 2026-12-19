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

#include <deque>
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
	struct CtObject;

	// A value computed at compile time. Booleans, integers, floats, strings,
	// types and lists are attributes. Instances of classes are objects owned by
	// the evaluation session, so they are not uniqued in the context and can be
	// changed in place. A default constructed value has not been assigned yet.
	class CtValue
	{
		public:
		CtValue() = default;
		CtValue(mlir::Attribute attribute): attribute(attribute) {}
		CtValue(CtObject* object): object(object) {}

		mlir::Attribute getAttribute() const { return attribute; }
		CtObject* getObject() const { return object; }
		bool isAssigned() const
		{
			return attribute != nullptr or object != nullptr;
		}

		private:
		mlir::Attribute attribute;
		CtObject* object = nullptr;
	};

	// An instance of a class created at compile time. Each field is a slot that
	// references can point to. The fields are never resized, so their addresses
	// stay valid while the session lives.
	struct CtObject
	{
		ClassType type;
		llvm::SmallVector<CtValue, 4> fields;
	};

	// Owns the slots and objects created while one top level evaluation runs,
	// such as one call in a type position or one static_print. Nested calls
	// share it, so arguments can reference the slots of their caller.
	class CtSession
	{
		public:
		CtValue* newSlot(CtValue initial = CtValue());
		CtObject* newObject(ClassType type);
		// copies objects recursively, other values are immutable
		CtValue copy(const CtValue& value);
		// stores a copy of value in slot. An object assigned to an object of the
		// same class is copied field by field into the existing fields, so
		// references to them stay valid.
		void assign(CtValue* slot, const CtValue& value);

		private:
		std::deque<CtValue> slots;
		std::deque<CtObject> objects;
	};

	// Makes a session available to the evaluations created while it lives:
	// the outermost scope creates it, nested scopes reuse it.
	class CtSessionScope
	{
		public:
		CtSessionScope();
		~CtSessionScope();
		CtSessionScope(const CtSessionScope&) = delete;
		CtSessionScope& operator=(const CtSessionScope&) = delete;
		CtSession& get() { return *session; }

		private:
		std::unique_ptr<CtSession> owned;
		CtSession* session;
	};

	// Executes the body of a compile time function for one call. Each operation
	// of the body implements CompileTimeEvaluable and uses this class to read
	// its operands, store its result and run its regions.
	class CompileTimeEvaluator
	{
		public:
		// The parameters of fun reference the slots of the arguments, so the
		// assignments to them are seen by the caller.
		CompileTimeEvaluator(
				mlir::ModuleOp module,
				CompileTimeFunctionOp fun,
				llvm::ArrayRef<CtValue*> arguments,
				mlir::Location callLocation);

		// Evaluates expressions outside of compile time functions, where
		// there is no parameter to replace.
		CompileTimeEvaluator(mlir::ModuleOp module, mlir::Location location);

		// Returns what the function returned, a TypeAttr for functions that
		// return types and an unassigned value for functions that return
		// nothing, or fails after emitting an error.
		mlir::FailureOr<CtValue> run();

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

		// Stores result in the slot of value, creating the slot if needed.
		void setValue(mlir::Value value, CtValue result);
		// Makes value reference slot, as a parameter references its argument
		// and a field access references the field.
		void bind(mlir::Value value, CtValue* slot);
		// The slot of value, or nullptr if it has none.
		CtValue* lookUpSlot(mlir::Value value);
		// Stores a copy of result in slot.
		void assign(CtValue* slot, const CtValue& result);
		// The value of value, after emitting an error if it is not known.
		mlir::FailureOr<CtValue> getValue(mlir::Value value);
		CtSession& getSession() { return session.get(); }
		// Returns the type a value of kind type stands for: a type argument, a
		// type parameter, a local variable holding a type or an element of a
		// list of types.
		mlir::FailureOr<mlir::Type> getType(mlir::Value value);
		mlir::FailureOr<bool> getBool(mlir::Value value);
		// Returns the value computed for value, after emitting an error if it
		// is not known at compile time.
		mlir::FailureOr<mlir::Attribute> getAttribute(mlir::Value value);
		void setYielded(mlir::ValueRange values);
		void setReturned(CtValue result) { returned = result; }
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
		// Values that are used in type positions through a placeholder, such as
		// a type parameter or an Int variable used as an array size, register
		// their slot so that instantiate sees their current value.
		void registerPlaceholder(mlir::Value value, CtValue* slot);
		void refreshSubstitutions();
		// the location of the operation being evaluated, or of the call
		mlir::Location currentLocation();
		mlir::FailureOr<mlir::Type> evaluateCalls(
				mlir::Type type, mlir::Location location);

		CtSessionScope session;
		mlir::ModuleOp module;
		CompileTimeFunctionOp fun;
		mlir::Location callLocation;
		TypeSubstitution substitutions;
		llvm::DenseMap<mlir::Type, CtValue*> placeholderSlots;
		llvm::DenseMap<mlir::Value, CtValue*> slots;
		llvm::SmallVector<mlir::Value, 1> yielded;
		std::optional<CtValue> returned;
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

	// Like the overload taking attributes, but each argument is a slot that
	// the parameter references, so the callee can change the variables of its
	// caller. The returned value may be an object or unassigned, for functions
	// that return nothing.
	mlir::FailureOr<CtValue> evaluateCompileTimeCall(
			mlir::ModuleOp module,
			llvm::StringRef name,
			llvm::ArrayRef<CtValue*> arguments,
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
	// compile time function: a type, an Int, a Bool, a Float, a StringLiteral
	// or a class whose fields are all of these kinds.
	bool isCompileTimeKind(mlir::Type kind);

	// Returns true if values of type exist only during compilation, because
	// type, or a field or template argument of it, is a type, as in a class
	// with a field declared as type x.
	bool isCompileTimeOnlyType(mlir::Type type);

	// Returns type where every evaluated compile time call has been replaced by
	// its result and every alias by the aliased type.
	mlir::Type removeCompileTimeShugar(mlir::Type type);

	// Returns the operation in the body of fun that cannot be evaluated by the
	// compiler, or nullptr if there is none.
	mlir::Operation* findNonEvaluableOperation(CompileTimeFunctionOp fun);
}	 // namespace mlir::rlc
