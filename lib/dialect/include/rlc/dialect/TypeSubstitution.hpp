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
#include <memory>

#include "mlir/IR/TypeRange.h"
#include "mlir/IR/Types.h"

namespace mlir::rlc
{
	// Replaces types, usually template parameters, with other types. Every
	// replacement happens at once: a type that was just substituted is never
	// substituted again, so swapping two parameters, as when instantiating
	// Pair<U, T> from a template declared as Pair<T, U>, gives the expected
	// result, and the result does not depend on the order of the replacements.
	class TypeSubstitution
	{
		public:
		TypeSubstitution() = default;

		// substitutes each element of from with the element of to at the same
		// position
		TypeSubstitution(mlir::TypeRange from, mlir::TypeRange to);

		template<typename Key>
		explicit TypeSubstitution(
				const llvm::DenseMap<Key, mlir::Type>& replacements)
		{
			for (const auto& [from, to] : replacements)
				add(from, to);
		}

		// replaces from with to, or with the newest replacement when called
		// twice with the same from
		void add(mlir::Type from, mlir::Type to);

		// the replacement of type, or nullptr when there is none
		mlir::Type lookup(mlir::Type type) const;

		bool empty() const { return replacements.empty(); }

		// returns type with every replacement applied to it and to the types it
		// contains, such as the fields of a class
		mlir::Type apply(mlir::Type type);

		// applies the substitution to the types and attributes of op, and to the
		// operations nested in it when nested is true
		void applyTo(mlir::Operation* op, bool nested = true);

		private:
		llvm::DenseMap<mlir::Type, mlir::Type> replacements;
		// results of apply, valid until the next call to add. Copies share them:
		// the interpreter copies the substitution of a template at every call.
		using Cache = llvm::DenseMap<mlir::Type, mlir::Type>;
		std::shared_ptr<Cache> cache = std::make_shared<Cache>();
	};
}	 // namespace mlir::rlc
