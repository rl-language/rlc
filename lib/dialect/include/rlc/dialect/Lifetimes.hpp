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

#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"
#include "mlir/IR/Operation.h"
#include "rlc/dialect/Lifecycle.hpp"

namespace mlir::rlc
{
	// Finds the values a function or action function owns, which are the
	// declarations that are not references and the results of calls that do
	// not return a reference, when their type requires a destructor, and the
	// points where each of them stops living and must be destroyed.
	//
	// A value stops living at each yield of the region that declares it, unless
	// the yield passes the value on, at the yields of the returns, breaks and
	// continues it reaches, without entering inner loops for the latter two,
	// and before the action statements of the region, since an action function
	// may never resume. Points that the value cannot reach because it is not
	// yet defined there are left out.
	class LifetimeAnalysis
	{
		public:
		struct End
		{
			mlir::Value value;
			// a yield, or an action, actions or subaction statement
			mlir::Operation* point;
		};

		LifetimeAnalysis(
				mlir::Operation* function,
				ValueTable& table,
				DestructorAnalysis& destructors);

		// the values that must be destroyed, in the order they were found
		llvm::ArrayRef<mlir::Value> getOwnedValues() const { return owned; }

		// each owned value with each of its end points, grouped by value in the
		// order of getOwnedValues
		llvm::ArrayRef<End> getEnds() const { return ends; }

		private:
		llvm::SmallVector<mlir::Value, 4> owned;
		llvm::SmallVector<End, 4> ends;
	};
}	 // namespace mlir::rlc
