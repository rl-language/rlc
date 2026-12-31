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

#include "rlc/dialect/Operations.hpp"

// A condition in the braces of an action can be a value of any type, called a
// validator, for which the program has
//
//   fun is_valid(Validator v, Frame frame, <ctx arguments>, <arguments>) ->
//   Bool
//
// For each action with a validator, the compiler declares a class with a field
// for each of its validators, and a private function that fills it:
//
//   cls FrameMoveToValidators:
//     Bool | Reach first
//   fun _validators_move_to(Frame frame, ...) -> FrameMoveToValidators
//
// A field is false when the validator was not built, because a condition
// before it does not hold or because the frame waits for something else.
//
// A frame that forwards the action of a child returns what the child returns,
// or, when several children give validators to the action, an alternative of
// their classes. With @classes, validators_of(action, frame) gives access to
// them, and returns FrameNoValidators for the other actions. AnyFrameValidators
// is the alternative of all that it returns, for a template to find which.
namespace mlir::rlc
{
	// Declares the classes and the functions of the actions of a frame, whose
	// types have just been deduced. The functions have no body yet.
	void declareValidators(ActionFunction function, mlir::IRRewriter& rewriter);

	// The classes that statement can fill: its own, or those of the action of
	// the child it forwards. None if they have no validators.
	llvm::SmallVector<mlir::Type, 2> validatorsOfStatement(
			ActionStatement statement);

	// Declares validators_of for the classes of the actions of a frame, which
	// are in the order of function.getActions(), and for the alternative of
	// all of them. groups has the classes that each member of
	// ResumptionFrameAction can fill.
	void declareValidatorsOf(
			ActionFunction function,
			mlir::IRRewriter& rewriter,
			llvm::ArrayRef<mlir::Type> actionTypes,
			mlir::Type anyActionType,
			llvm::ArrayRef<llvm::SmallVector<mlir::Type, 2>> groups);

	// Writes the bodies of the functions above and turns the validators of
	// conditions into calls to is_valid. It runs once every signature is known.
	mlir::LogicalResult defineValidators(mlir::ModuleOp module);
}	 // namespace mlir::rlc
