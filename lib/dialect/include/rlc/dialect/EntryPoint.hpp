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

#include <string>

#include "mlir/IR/BuiltinOps.h"

namespace mlir::rlc
{
	class FunctionOp;

	// What a fuzzer prints of the steps it does, numbered as the constants of
	// stdlib/entry/fuzzing.rl.
	enum class FuzzPrint
	{
		nothing,
		actions,
		clicks,
		tree
	};

	// A template of the standard library that a program can start from, such as
	// a fuzzer. It is called like its file, entry/LIBRARY.rl, and takes a new
	// game of an action of the program. EmitEntryPointsPass writes the function
	// that calls it.
	struct EntryPoint
	{
		// the name of the function to write
		std::string name;
		// the name of the template and of its file
		std::string library;
		// the function takes a Vector<Byte>, as those that libFuzzer calls
		bool takesInput = false;
		// the user asked for this template, so a function of the program with
		// the same name is a mistake instead of a replacement
		bool isRequired = false;
		FuzzPrint print = FuzzPrint::nothing;
	};

	// The function of the program that is there already, or null.
	FunctionOp findEntryFunction(ModuleOp module, const EntryPoint& entry);

	// Set on actions with @classes, to the alternative of all of their actions,
	// to the alternative of their groups and to the alternative of all that
	// validators_of can return for one of the actions.
	inline constexpr llvm::StringLiteral anyActionTypeAttr = "any_action_type";
	inline constexpr llvm::StringLiteral resumptionTypeAttr =
			"resumption_action_type";
	inline constexpr llvm::StringLiteral anyValidatorsTypeAttr =
			"any_validators_type";
}	 // namespace mlir::rlc
