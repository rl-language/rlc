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

// The rules that decide how values are initialized, copied and destroyed when
// the program does not define init, assign or drop for their type. The passes
// that emit the implicit functions follow them, and so must any other part of
// the compiler that gives meaning to values, so that they cannot disagree.

#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/DenseSet.h"
#include "mlir/IR/Types.h"
#include "rlc/dialect/OverloadResolver.hpp"
#include "rlc/dialect/SymbolTable.h"

namespace mlir::rlc
{
	class ModuleBuilder;

	// The function the module declares for name with the given arguments, such
	// as the init, assign or drop of a type, or nullptr. Implicit functions
	// emitted by the compiler are found too, once they are declared.
	mlir::Value findLifecycleFunction(
			ValueTable& table, llvm::StringRef name, mlir::TypeRange arguments);

	// Integers, floats, booleans and pointers, which are initialized to zero,
	// false or null without calling a function.
	bool isZeroInitializedScalar(mlir::Type type);

	// Integers, floats and booleans, which are copied without calling a
	// function.
	bool isCopiedScalar(mlir::Type type);

	// How a value is initialized when its type has no init function and is not
	// a zero initialized scalar.
	enum class ImplicitInit
	{
		// every byte is zero: the type contains no class
		zero,
		// each member is initialized in order
		members,
		// each element is initialized in order
		elements,
		// the first member of the alternative becomes active and is initialized
		firstMember,
		// nothing is done, as for pointers to classes
		none
	};
	ImplicitInit implicitInitOf(mlir::Type type);

	// Decides which types can be copied by moving their bytes, because copying
	// them calls no function the program defines. Types whose copy the program
	// defines, and types whose implicit assign has not been declared, are not
	// trivial.
	class TrivialCopyAnalysis
	{
		public:
		explicit TrivialCopyAnalysis(ModuleBuilder& builder);

		// Copying an existing struct never invokes its initializer. Replacing the
		// active member of an alternative, activating, can invoke it.
		bool isTrivial(mlir::Type type, bool activating = false);

		// The assign function of type was just declared by the compiler. The
		// types that contain it must not have been analyzed yet.
		void addImplicitCopy(mlir::Type type) { implicitCopies.insert(type); }

		private:
		bool compute(mlir::Type type, bool activating);

		OverloadResolver resolver;
		llvm::DenseSet<mlir::Type> implicitCopies;
		llvm::DenseMap<mlir::Type, bool> copies;
		llvm::DenseMap<mlir::Type, bool> activations;
	};

	// How a value of type target is assigned a value of type source when no
	// assign function is defined for them.
	enum class ImplicitCopy
	{
		// the bytes of the source replace those of the target
		bytes,
		// each element is assigned in order
		elements,
		// each member is assigned in order
		members,
		// the member of the source that is active is assigned to the target
		alternative,
		// the source is a member of the alternative target: unless that member
		// is already active, the active one is destroyed and the new one is
		// activated and initialized, then the source is assigned to it
		activateMember,
		// as activateMember, but activating the member has no effect, so the
		// member is activated and its bytes replaced
		activateMemberBytes
	};
	ImplicitCopy implicitCopyOf(
			mlir::Type target, mlir::Type source, TrivialCopyAnalysis& copies);

	// Decides which types need their values to be destroyed: those with a drop
	// function, and those containing values that need it.
	// Template parameters require it, since the type they stand for may.
	// Results are remembered, so the analysis must not outlive changes to the
	// drop functions the module declares, except for the implicit ones, which
	// follow these rules.
	//
	// When a type has no drop function, its members, its elements or its active
	// member that require destruction are destroyed, and nothing else is done.
	class DestructorAnalysis
	{
		public:
		bool requiresDestructor(ValueTable& table, mlir::Type type);

		private:
		llvm::DenseMap<mlir::Type, bool> cache;
	};
}	 // namespace mlir::rlc
