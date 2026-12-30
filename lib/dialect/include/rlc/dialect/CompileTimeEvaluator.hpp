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
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/raw_ostream.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Location.h"
#include "mlir/IR/Types.h"
#include "mlir/IR/Value.h"
#include "rlc/dialect/Lifecycle.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/SymbolTable.h"
#include "rlc/dialect/TypeSubstitution.hpp"

namespace mlir::rlc
{
	struct CtComposite;
	struct CtHeapBlock;

	// A value computed by the evaluator. Booleans, integers and floats are
	// stored inline. Strings, types and lists are attributes. Instances of
	// classes, arrays and alternatives are composites owned by the value that
	// holds them: copying a value copies its composite, so values never share
	// storage. Functions and pointers to heap blocks are handles.
	class CtValue
	{
		public:
		enum class Kind : uint8_t
		{
			// a variable holding a type before it is assigned
			unassigned,
			// storage that has been created but not initialized, as in compiled
			// code before an init function runs
			uninitialized,
			boolean,
			integer,
			real,
			attribute,
			composite,
			function,
			pointer
		};

		// Location of the selected return, independent of the interned type.
		mlir::LocationAttr origin;
		CtValue() = default;
		// decodes booleans, integers and floats into inline values
		CtValue(mlir::Attribute attribute);
		CtValue(const CtValue& other);
		CtValue(CtValue&& other) = default;
		CtValue& operator=(const CtValue& other);
		CtValue& operator=(CtValue&& other) = default;
		~CtValue();

		static CtValue uninitialized();
		static CtValue boolean(bool value);
		// value is truncated to width bits and sign extended
		static CtValue integer(int64_t value, unsigned width);
		static CtValue real(double value);
		static CtValue function(mlir::Operation* function);
		// an instance of the template function, whose signature is instance
		static CtValue function(
				mlir::Operation* function, mlir::FunctionType instance);
		// the precondition of function, which returns whether a call to
		// function with the same arguments would respect it
		static CtValue precondition(mlir::Operation* function);
		// One of the functions an action function defines: the one that starts
		// it, its is_done function, or the function of its member-th distinct
		// action statement.
		static constexpr int64_t notAnActionMember = -3;
		static constexpr int64_t actionStart = -1;
		static constexpr int64_t actionIsDone = -2;
		static CtValue actionMember(mlir::Operation* action, int64_t member);
		// the same function, called through can
		CtValue asPrecondition() const;
		static CtValue pointer(CtHeapBlock* block);
		static CtValue composite(std::unique_ptr<CtComposite> composite);

		Kind getKind() const { return kind; }
		bool isAssigned() const { return kind != Kind::unassigned; }
		bool isInitialized() const
		{
			return kind != Kind::unassigned and kind != Kind::uninitialized;
		}
		bool getBool() const { return integerValue != 0; }
		int64_t getInt() const { return integerValue; }
		unsigned getWidth() const { return width; }
		double getReal() const { return realValue; }
		// the attribute of strings, types and lists, nullptr for other kinds
		mlir::Attribute getAttribute() const
		{
			return kind == Kind::attribute ? attribute : nullptr;
		}
		CtComposite* getComposite() const { return compositeValue.get(); }
		mlir::Operation* getFunction() const
		{
			return kind == Kind::function ? functionValue : nullptr;
		}
		// the signature of the instance of a template function, or nullptr
		mlir::FunctionType getInstance() const
		{
			if (kind != Kind::function)
				return nullptr;
			return mlir::dyn_cast_or_null<mlir::FunctionType>(
					mlir::dyn_cast_or_null<mlir::TypeAttr>(attribute)
							? mlir::cast<mlir::TypeAttr>(attribute).getValue()
							: nullptr);
		}
		bool isPrecondition() const
		{
			return kind == Kind::function and integerValue != 0;
		}
		// which function of an action function this is, or notAnActionMember
		int64_t getActionMember() const
		{
			return kind == Kind::function ? actionMemberIndex : notAnActionMember;
		}
		bool isActionMember() const
		{
			return getActionMember() != notAnActionMember;
		}
		CtHeapBlock* getPointer() const { return pointerValue; }

		// The value as an attribute, for the parts of the compiler that store
		// it in the IR. Returns nullptr for composites, functions, pointers and
		// values that are not initialized.
		mlir::Attribute toAttribute(mlir::MLIRContext* context) const;

		private:
		Kind kind = Kind::unassigned;
		unsigned width = 0;
		int64_t integerValue = 0;
		double realValue = 0;
		mlir::Attribute attribute;
		std::unique_ptr<CtComposite> compositeValue;
		mlir::Operation* functionValue = nullptr;
		CtHeapBlock* pointerValue = nullptr;
		int64_t actionMemberIndex = notAnActionMember;
	};

	// An instance of a class, an array or an alternative. A class has a field
	// per member, an array an element per entry and an alternative a field per
	// member, of which active is the one in use. Fields are never added or
	// removed, so references to them stay valid while the composite lives.
	struct CtComposite
	{
		mlir::Type type;
		int64_t active = 0;
		llvm::SmallVector<CtValue, 4> fields;
	};

	// Memory returned by malloc_op. Freeing a block keeps it, marked as freed,
	// so that later uses are reported instead of reading other memory.
	struct CtHeapBlock
	{
		mlir::Type elementType;
		// a deque, so that growing a block keeps references to its elements
		std::deque<CtValue> elements;
		bool freed = false;
	};

	// State shared by the evaluations of one top level evaluation, such as
	// one call in a type position, one static_print or one interpreted
	// program.
	class CtSession
	{
		public:
		enum class Mode
		{
			// evaluates compile time functions during type checking
			compileTime,
			// runs a whole program, after its operations have been lowered
			interpret
		};

		explicit CtSession(Mode mode = Mode::compileTime): mode(mode) {}

		Mode getMode() const { return mode; }
		bool isInterpreting() const { return mode == Mode::interpret; }

		// Stores a copy of value in slot. A composite assigned to a composite of
		// the same type is copied element by element into the existing fields,
		// so references to them stay valid.
		static void assign(CtValue& slot, const CtValue& value);

		CtHeapBlock* allocate(mlir::Type elementType, int64_t count);

		// the slot of a constant global, created on first use
		CtValue* getGlobal(mlir::Operation* global, bool& created);

		// where print functions write
		llvm::raw_ostream& getOutput();
		void setOutput(llvm::raw_ostream* stream) { output = stream; }

		// loops longer than this and calls nested deeper than this fail
		int64_t maxLoopIterations = 1000000;
		int64_t maxCallDepth = 128;
		// the interpreter runs programs right after type checking: constructs,
		// assignments, destructions and templates are not lowered yet, so it
		// follows the rules of Lifecycle.hpp itself. Their state is created on
		// first use.
		ModuleBuilder& getBuilder(mlir::ModuleOp module);
		TrivialCopyAnalysis& getCopies(mlir::ModuleOp module);
		DestructorAnalysis& getDestructors() { return destructors; }
		// the values of function that stop living at each point, see
		// LifetimeAnalysis
		using LifetimeEnds =
				llvm::DenseMap<mlir::Operation*, llvm::SmallVector<mlir::Value, 2>>;
		const LifetimeEnds& getLifetimeEnds(
				mlir::ModuleOp module, mlir::Operation* function);
		// the init, assign or drop function the program defines for
		// arguments, with the signature of its instance when it is a template
		struct LifecycleFunction
		{
			mlir::Operation* function = nullptr;
			mlir::FunctionType instance = nullptr;
			explicit operator bool() const { return function != nullptr; }
		};
		LifecycleFunction lookUpLifecycleFunction(
				mlir::ModuleOp module, llvm::StringRef name, mlir::TypeRange arguments);

		// what evaluateCalls returns for each type. Only used by the
		// interpreter, since types are complete after type checking.
		llvm::DenseMap<mlir::Type, mlir::Type> evaluatedTypes;

		// whether a type respects a trait. Only used by the interpreter.
		llvm::DenseMap<std::pair<mlir::Type, mlir::Type>, bool> respectedTraits;

		// what the template parameters of a function stand for, by its
		// signature and by that of the instance. Only used by the interpreter.
		llvm::DenseMap<std::pair<mlir::Type, mlir::Type>, TypeSubstitution>
				instances;

		// A function being run by the interpreter and where it was called.
		struct Frame
		{
			mlir::Operation* function;
			mlir::Location callLocation;
			// the type of the instance run, for templates
			mlir::FunctionType instance;
		};
		// the calls being run, the outermost first
		std::vector<Frame> callStack;

		// what the interpreter knows about the action functions of the module
		// it runs, see InterpretActions.cpp
		std::shared_ptr<void> actionState;

		// which function of the standard library each function is, see
		// InterpretLibrary.cpp
		llvm::DenseMap<mlir::Operation*, int> libraryFunctions;

		// the names given to export_always, in the order they were given
		llvm::SetVector<mlir::Attribute> exports;

		// How to evaluate the operations of each name, or nullptr for those
		// that only the interpreter runs. Looking up an interface is slow, and
		// happens for every operation.
		llvm::DenseMap<mlir::OperationName, const void*> evaluables;

		private:
		Mode mode;
		llvm::raw_ostream* output = nullptr;
		std::vector<std::unique_ptr<CtHeapBlock>> blocks;
		llvm::DenseMap<mlir::Operation*, std::unique_ptr<CtValue>> globals;
		std::unique_ptr<ModuleBuilder> builder;
		std::unique_ptr<TrivialCopyAnalysis> copies;
		DestructorAnalysis destructors;
		std::map<std::pair<std::string, const void*>, LifecycleFunction>
				lifecycleFunctions;
		llvm::DenseMap<mlir::Operation*, std::unique_ptr<LifetimeEnds>>
				lifetimeEnds;
	};

	// Makes a session available to the evaluations created while it lives:
	// the outermost scope creates it with the given mode, nested scopes reuse
	// it.
	class CtSessionScope
	{
		public:
		explicit CtSessionScope(
				CtSession::Mode mode = CtSession::Mode::compileTime);
		~CtSessionScope();
		CtSessionScope(const CtSessionScope&) = delete;
		CtSessionScope& operator=(const CtSessionScope&) = delete;
		CtSession& get() { return *session; }

		private:
		std::unique_ptr<CtSession> owned;
		CtSession* session;
	};

	// Executes the body of a function for one call. Each operation of the body
	// either implements CompileTimeEvaluable, or, when a program is
	// interpreted, is handled by interpretOperation. Operations use this class
	// to read their operands, store their results and run their regions. The
	// evaluator owns the slots of the values of the call, which are released
	// when it is destroyed.
	class CompileTimeEvaluator
	{
		public:
		// The parameters of fun reference the slots of the arguments, so the
		// assignments to them are seen by the caller. fun is a compile time
		// function or, when interpreting, a function of the program.
		CompileTimeEvaluator(
				mlir::ModuleOp module,
				mlir::Operation* fun,
				llvm::ArrayRef<CtValue*> arguments,
				mlir::Location callLocation);

		// Evaluates expressions outside of compile time functions, where
		// there is no parameter to replace.
		CompileTimeEvaluator(mlir::ModuleOp module, mlir::Location location);

		// Runs the body of the function. Returns what the function returned,
		// a TypeAttr for functions that return types and an unassigned value
		// for functions that return nothing, or fails after emitting an error.
		mlir::FailureOr<CtValue> run();

		// Evaluates the precondition of the function with the arguments given
		// to the constructor. A function without precondition always respects
		// it.
		mlir::FailureOr<bool> runPrecondition();

		// Makes the call an instance of the template function, whose
		// signature is instance: the template parameters stand for the types
		// they take in it.
		void setInstance(mlir::FunctionType instance);
		// After run, the slot a function returning a reference returned.
		CtValue* getReturnedSlot() const { return returnedSlot; }

		// Runs the operations of region until one of them returns.
		mlir::LogicalResult runRegion(mlir::Region& region);
		// Runs the operations of block from begin to its end, stopping in the
		// same cases as runRegion.
		mlir::LogicalResult runBlockFrom(
				mlir::Block& block, mlir::Block::iterator begin);
		// Runs op, which is not a terminator of the block being run.
		mlir::LogicalResult runOperation(mlir::Operation& op);
		// Runs region and returns the value it yields.
		mlir::FailureOr<mlir::Value> runExpression(mlir::Region& region);
		// Runs region and returns the values it yields.
		mlir::FailureOr<llvm::SmallVector<mlir::Value, 2>> runExpressions(
				mlir::Region& region);

		// The replacements of types in the current call. Statements that
		// iterate over fields replace the type of their variables for the
		// duration of each iteration.
		TypeSubstitution& getSubstitutions() { return substitutions; }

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
		// The slot of value, or nullptr if it has none. When interpreting,
		// functions and globals have slots too.
		CtValue* lookUpSlot(mlir::Value value);
		// The slot of value, after emitting an error if it has none.
		mlir::FailureOr<CtValue*> getSlot(mlir::Value value);
		// A slot owned by this evaluation, released with it.
		CtValue* newSlot(CtValue initial = CtValue());
		// Stores a copy of result in slot.
		void assign(CtValue* slot, const CtValue& result);
		// The slot of value, after emitting an error if it is not known or not
		// assigned.
		mlir::FailureOr<CtValue*> getAssigned(mlir::Value value);
		// A copy of the value of value, after emitting an error if it is not
		// known.
		mlir::FailureOr<CtValue> getValue(mlir::Value value);
		// Like getValue, but also fails if the value is not initialized.
		mlir::FailureOr<CtValue*> getInitialized(mlir::Value value);
		CtSession& getSession() { return session.get(); }
		// whether this call runs program code. Compile time functions keep their
		// own rules even when a running program calls them.
		bool isInterpreting()
		{
			return getSession().isInterpreting() and
						 not mlir::isa_and_nonnull<CompileTimeFunctionOp>(fun);
		}

		// Returns the type a value of kind type stands for: a type argument, a
		// type parameter, a local variable holding a type or an element of a
		// list of types.
		mlir::FailureOr<mlir::Type> getType(mlir::Value value);
		mlir::FailureOr<bool> getBool(mlir::Value value);
		// Returns the value computed for value as an attribute, after emitting
		// an error if it is not known at compile time or is a composite.
		mlir::FailureOr<mlir::Attribute> getAttribute(mlir::Value value);
		void setYielded(mlir::ValueRange values);
		void setReturned(CtValue result) { returned = std::move(result); }
		void setReturnedSlot(CtValue* slot)
		{
			returnedSlot = slot;
			returned = CtValue();
		}
		// whether a return was evaluated, or the action function being run
		// suspended at an action statement, which leaves the body the same way
		bool hasReturned() const { return returned.has_value() or suspended; }
		// The frame of the action function this call runs, while one is run:
		// the action stops at an action statement, after setSuspended.
		CtValue* getActionFrame() const { return actionFrame; }
		void setActionFrame(CtValue* frame) { actionFrame = frame; }
		void setSuspended() { suspended = true; }
		bool isSuspended() const { return suspended; }
		mlir::Operation* getFunction() const { return fun; }
		mlir::ModuleOp getModule() const { return module; }
		// the location of the operation being evaluated, or of the call
		mlir::Location currentLocation();

		// a break or continue statement that was evaluated and has not yet
		// reached its loop
		enum class Jump
		{
			none,
			breakLoop,
			continueLoop
		};
		void setJump(Jump value) { jump = value; }

		// Destroys the values of a type checked program that stop living at
		// point, a yield. The values of a yield that passes values on to the
		// operation containing it are destroyed once that operation has read
		// them, by flushLifetimeEnds.
		mlir::LogicalResult endLifetimes(mlir::Operation* point);
		mlir::LogicalResult flushLifetimeEnds(mlir::Operation* reader);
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
		mlir::FailureOr<mlir::Type> evaluateCalls(
				mlir::Type type, mlir::Location location);

		CtSessionScope session;
		mlir::ModuleOp module;
		mlir::Operation* fun;
		mlir::Location callLocation;
		TypeSubstitution substitutions;
		llvm::DenseMap<mlir::Type, CtValue*> placeholderSlots;
		llvm::DenseMap<mlir::Value, CtValue*> slots;
		std::deque<CtValue> owned;
		llvm::SmallVector<mlir::Value, 1> yielded;
		std::optional<CtValue> returned;
		CtValue* returnedSlot = nullptr;
		Jump jump = Jump::none;
		CtValue* actionFrame = nullptr;
		bool suspended = false;
		// values whose destruction waits for the operation that reads a yield
		llvm::SmallVector<std::pair<mlir::Operation*, mlir::Value>, 2> pendingEnds;
		// the operation being evaluated, errors about its operands point to it
		mlir::Operation* current = nullptr;
		std::unique_ptr<mlir::rlc::ModuleBuilder> builder;
	};

	// Returns the region holding the body of fun, a compile time function or
	// a function of the program.
	mlir::Region& getFunctionBody(mlir::Operation* fun);

	// Calls fun, a function of the program or a compile time function, with
	// arguments, which its parameters reference. When fun returns a reference
	// the result is bound to returnedSlot.
	mlir::FailureOr<CtValue> callFunction(
			mlir::ModuleOp module,
			mlir::Operation* fun,
			llvm::ArrayRef<CtValue*> arguments,
			mlir::Location callLocation,
			CtValue** returnedSlot = nullptr,
			mlir::FunctionType instance = nullptr);

	// Prints an error the way the compiled program does when it aborts, and
	// emits it so that the calls that led to it are shown.
	mlir::LogicalResult reportAbort(
			mlir::Location location, llvm::StringRef message, CtSession& session);

	// Runs fun if it is one of a few functions of Vector and String that are too
	// slow to interpret (InterpretLibrary.cpp). Returns nothing, without
	// changing anything, if fun must be interpreted.
	std::optional<CtValue> callLibraryFunction(
			CtSession& session,
			mlir::Operation* fun,
			llvm::ArrayRef<CtValue*> arguments,
			CtValue** returnedSlot);

	// Action functions, while a program is interpreted (InterpretActions.cpp).
	// The frame of an action holds everything that lives from one action
	// statement to the next, as in compiled code, so an action resumes by
	// running its body from the statement its resume_index designates.

	// Calls callee, a function an action function defines, with arguments, or
	// evaluates its precondition when callee came from can.
	mlir::FailureOr<CtValue> callActionMember(
			mlir::ModuleOp module,
			const CtValue& callee,
			llvm::ArrayRef<CtValue*> arguments,
			mlir::Location callLocation);
	// Stops the action being run at op, an action statement or actions
	// statement reached while running forward.
	mlir::LogicalResult suspendAction(
			mlir::Operation* op, CompileTimeEvaluator& evaluator);
	// Whether the action whose frame is in slot has ended.
	mlir::FailureOr<bool> isActionDone(CtValue* frame, mlir::Location location);
	// Stores the value its initializer computed, in temporary, into the field
	// of the frame that declaration, a frm variable, stands for.
	mlir::LogicalResult declareFrameVariable(
			DeclarationStatement declaration,
			CtValue* temporary,
			CompileTimeEvaluator& evaluator);

	// Executes op, which has no compile time semantics, while a program is
	// interpreted. Defined with the interpreter.
	mlir::LogicalResult interpretOperation(
			mlir::Operation* op, CompileTimeEvaluator& evaluator);

	// The slot of a value defined at module level, such as a function or a
	// global, while a program is interpreted. Returns nullptr for other values.
	CtValue* interpretModuleValue(
			mlir::Value value, CompileTimeEvaluator& evaluator);

	// Creates a value of type whose scalars are not initialized.
	CtValue makeUninitialized(mlir::Type type);

	// The lifecycle of values while a type checked module is interpreted,
	// following Lifecycle.hpp: init, assign and drop functions of the program
	// are called, and the implicit rules apply to the other types.

	// Initializes slot as a new value of type.
	mlir::LogicalResult initializeValue(
			CompileTimeEvaluator& evaluator,
			CtValue* slot,
			mlir::Type type,
			mlir::Location location);

	// Assigns the value in source, of type sourceType, to target, of type
	// targetType. sourceType is either targetType or, when targetType is an
	// alternative, one of its members.
	mlir::LogicalResult assignValue(
			CompileTimeEvaluator& evaluator,
			CtValue* target,
			mlir::Type targetType,
			CtValue* source,
			mlir::Type sourceType,
			mlir::Location location);

	// Destroys the value in slot, of type type.
	mlir::LogicalResult destroyValue(
			CompileTimeEvaluator& evaluator,
			CtValue* slot,
			mlir::Type type,
			mlir::Location location);
	// Creates a value of type whose scalars are zero, false or empty.
	mlir::FailureOr<CtValue> makeZero(mlir::Type type, mlir::Location location);

	// Returns the globals of module initialized by a call, each after the
	// globals its initializer reads: the order in which programs initialize
	// them before main. Fails after emitting an error if one depends on its
	// own value.
	mlir::FailureOr<llvm::SmallVector<ConstantGlobalOp, 4>>
	orderGlobalInitializers(mlir::ModuleOp module);

	// The attribute of a module whose program can only use memory and write its
	// output while it is interpreted.
	inline constexpr llvm::StringLiteral safeProgramAttrName = "rlc.safe";

	// The attribute of a module with the names that its program gave to
	// export_always while it was interpreted.
	inline constexpr llvm::StringLiteral exportsAttrName = "rlc.exports";

	// Runs the function named entry, main by default, of module, writing what
	// it prints on output. The function takes no arguments. When it returns a
	// String the text of the string is written on output too. Returns the
	// integer the function returned, 0 for other results, or fails after
	// emitting an error.
	mlir::FailureOr<int64_t> interpretMain(
			mlir::ModuleOp module,
			llvm::raw_ostream& output,
			llvm::StringRef entry = "main",
			bool interactive = false);

	class ActionFunction;
	mlir::FailureOr<int64_t> interactWithAction(
			mlir::ModuleOp module, ActionFunction action, llvm::raw_ostream& output);

	// Prints a value as written in source code. Strings are quoted when quoted
	// is true.
	std::string prettyValue(const CtValue& value, bool quoted = false);

	// Returns the operations of module except the compile time functions.
	// Passes that lower statements run on these only: the bodies of compile
	// time functions are evaluated, unchanged, when templates are instantiated.
	llvm::SmallVector<mlir::Operation*, 4> nonCompileTimeOperations(
			mlir::ModuleOp module);

	// The functions of a module by name, for the lookups below, which otherwise
	// visit the whole module each time. It is used while it lives, so no
	// function with a new name can be declared then, except the implicit ones,
	// and no compile time function can be erased.
	class FunctionNamesScope
	{
		public:
		explicit FunctionNamesScope(mlir::ModuleOp module);
		~FunctionNamesScope();
		FunctionNamesScope(const FunctionNamesScope&) = delete;
		FunctionNamesScope& operator=(const FunctionNamesScope&) = delete;

		// the scope of module that lives now, or nullptr
		static const FunctionNamesScope* of(mlir::ModuleOp module);

		llvm::ArrayRef<CompileTimeFunctionOp> compileTimeFunctions(
				llvm::StringRef name) const
		{
			auto found = compileTime.find(name);
			if (found == compileTime.end())
				return {};
			return found->second;
		}
		bool hasFunction(llvm::StringRef name) const
		{
			return functions.contains(name);
		}

		private:
		mlir::ModuleOp module;
		const FunctionNamesScope* outer;
		llvm::StringMap<llvm::SmallVector<CompileTimeFunctionOp, 1>> compileTime;
		llvm::StringSet<> functions;
	};

	// Makes the evaluations of calls use builder while it lives, instead of
	// building the tables of the whole module each time. Whoever creates it must
	// keep the table of builder up to date: a function that is erased must leave
	// it, and one that evaluations must find has to be added to it.
	class ModuleBuilderScope
	{
		public:
		ModuleBuilderScope(mlir::ModuleOp module, ModuleBuilder& builder);
		~ModuleBuilderScope();
		ModuleBuilderScope(const ModuleBuilderScope&) = delete;
		ModuleBuilderScope& operator=(const ModuleBuilderScope&) = delete;

		// the builder shared for module now, or nullptr
		static ModuleBuilder* of(mlir::ModuleOp module);

		private:
		mlir::ModuleOp module;
		ModuleBuilder& builder;
		const ModuleBuilderScope* outer;
	};

	// Returns the compile time functions of module named name, in order.
	llvm::SmallVector<CompileTimeFunctionOp, 4> compileTimeFunctionsNamed(
			mlir::ModuleOp module, llvm::StringRef name);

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

	inline bool isTypeListBuiltin(mlir::ModuleOp module, llvm::StringRef name)
	{
		return (name == "field_types" || name == "field_paths" || name == "path_steps" || name == "function_inputs" ||
						name == "alternative_types") &&
					 isCompileTimeBuiltin(module, name);
	}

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

	// Whether a call at compile time is about the type of a field of a
	// `for field of`, which is only known when the loop is expanded.
	bool dependsOnFieldLoop(mlir::Operation* op);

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
