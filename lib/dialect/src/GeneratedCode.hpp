/*
Copyright 2026 Massimo Fioravanti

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

#include "mlir/IR/PatternMatch.h"
#include "rlc/dialect/Operations.hpp"

// What the compiler needs to write declarations and bodies of functions that
// are not in the source, such as those of actions with @classes. Everything
// declared here is marked as synthetic, and is inserted where the rewriter is.
namespace mlir::rlc
{
	ClassType declareGeneratedClass(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			llvm::StringRef name,
			llvm::ArrayRef<ClassFieldAttr> fields);

	// using name = member | member ...
	AlternativeType declareGeneratedAlternative(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			llvm::StringRef name,
			llvm::ArrayRef<mlir::Type> members);

	// The function has no body. The rewriter is left after it.
	FunctionOp declareGeneratedFunction(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			llvm::StringRef name,
			llvm::ArrayRef<mlir::Type> inputs,
			llvm::ArrayRef<llvm::StringRef> names,
			mlir::TypeRange outputs);

	// Adds a block with the arguments of function to region, which is its body
	// or its precondition. The rewriter is left inside of it.
	mlir::Block* startGeneratedBlock(
			mlir::IRRewriter& rewriter, FunctionOp function, mlir::Region& region);

	// Adds the type of the frame of an action function and those of its ctx
	// arguments, which is what its actions are called with.
	void addFrameInputs(
			ActionFunction function,
			llvm::SmallVectorImpl<mlir::Type>& types,
			llvm::SmallVectorImpl<llvm::StringRef>& names);

	// if condition(): then()
	// The rewriter is left after the statement.
	void emitGeneratedIf(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			llvm::function_ref<mlir::Value()> condition,
			llvm::function_ref<void()> then);

	// return value()
	void emitGeneratedReturn(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			mlir::Type type,
			llvm::function_ref<mlir::Value()> value);

	// whether index is in [begin, end)
	mlir::Value emitIsInRange(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			mlir::Value index,
			int64_t begin,
			int64_t end);
}	 // namespace mlir::rlc
