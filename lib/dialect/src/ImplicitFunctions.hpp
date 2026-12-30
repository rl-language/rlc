#pragma once

#include <deque>
#include <functional>

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "rlc/dialect/Lifecycle.hpp"
#include "rlc/dialect/Operations.hpp"

namespace mlir::rlc
{
	// Declares and writes the init, assign and drop functions that the program
	// does not define, for the types that need them.
	//
	// It is a queue, so that nothing has to search the module for what is left to
	// do: whoever adds an operation to the module must pass it to add, and each
	// operation is looked at once.
	//
	//   while there is something to do:
	//     if an operation was added:
	//       declare the functions of the types it uses, and call them
	//     else:
	//       write the body of a declared function, and add it
	//
	// All of the functions of a type are declared before any body is written,
	// since how a type is copied depends on how its members are.
	class ImplicitFunctions
	{
		public:
		struct Kinds
		{
			bool assign = false;
			bool init = false;
			bool drop = false;
		};

		ImplicitFunctions(ModuleBuilder& builder, mlir::ModuleOp module, Kinds kinds);

		// op is a child of the module that is not known yet
		void add(mlir::Operation* op) { added.push_back(op); }
		void addWholeModule();

		// Called on each operation that was added, once what it needs is declared.
		std::function<void(mlir::Operation*)> onVisited;

		// When it returns every function that was declared has a body.
		mlir::LogicalResult run();

		DestructorAnalysis& getDestructors() { return destructors; }

		private:
		mlir::LogicalResult visit(mlir::Operation* op);

		// Declare the functions of type and of all the types inside of it.
		void requestAssign(mlir::Type type);
		void requestInit(mlir::Type type);
		void requestDrop(mlir::Type type);

		mlir::rlc::FunctionOp declareAssign(mlir::Type type);
		mlir::Value declareInit(mlir::Type type);

		// Replace the operation with a call to the function of its type, unless
		// it depends on template parameters.
		mlir::LogicalResult lower(ImplicitAssignOp op);
		void lower(ConstructOp op);
		void lower(InplaceInitializeOp op);
		// The init function of type, instantiated before user if it is a template.
		// Null for types that need none.
		mlir::Value initToCall(mlir::Type type, mlir::Operation* user);

		void writeAssign(FunctionOp function);
		void writeInit(FunctionOp function);
		void writeDrop(FunctionOp function);

		ModuleBuilder& builder;
		mlir::ModuleOp module;
		Kinds kinds;
		TrivialCopyAnalysis copies;
		DestructorAnalysis destructors;

		std::deque<mlir::Operation*> added;
		using Writer = void (ImplicitFunctions::*)(FunctionOp);
		std::deque<std::pair<FunctionOp, Writer>> withoutBody;

		// The types that were requested. Walking a type is slow and many
		// operations have the same, so the ones walked are kept as well.
		llvm::DenseSet<mlir::Type> assignRoots, initRoots, dropRoots;
		llvm::DenseSet<mlir::Type> assignTypes, dropTypes;
		llvm::DenseMap<mlir::Type, mlir::Value> initTypes;
	};
}	 // namespace mlir::rlc
