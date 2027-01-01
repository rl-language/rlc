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
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "llvm/ADT/StringMap.h"
#include "llvm/Support/LSP/Protocol.h"
#include "mlir/IR/BuiltinOps.h"
#include "rlc/dialect/Operations.hpp"

namespace mlir::rlc::lsp
{
	// A name written in a type, such as the Board, slots and Side of
	// Board.slots[Side], and what it refers to.
	struct TypeMention
	{
		std::string file;
		llvm::lsp::Range range;
		// a class, an alias, a trait, a function, a map, or the field of a path
		mlir::Operation* target;
		// what a call to a map or a compile time function gives, if known
		mlir::Type result;
	};

	// A name that fits where somebody writes a value such as Area{padding: 15}.
	struct LiteralSuggestion
	{
		enum class Kind
		{
			field,
			enumMember,
			type,
			keyword
		};
		std::string name;
		Kind kind;
		// the type of a field, or the enum of a member
		mlir::Type type;
	};

	// Finds what the names written in the types of a program refer to. It reads
	// the text of the types, because checked types do not have the position of
	// their parts. A map is represented by its first rule.
	class TypeMentions
	{
		public:
		// contents are those of the file of module, which may not be saved
		TypeMentions(mlir::ModuleOp module, llvm::StringRef contents);
		~TypeMentions();

		// the mention at a position of the file of the module, or null
		const TypeMention* at(const llvm::lsp::Position& position);

		// every mention of target in all of the files of the program
		std::vector<TypeMention> of(mlir::Operation* target);

		// the class, alias, trait or function with that name, or null
		mlir::Operation* named(llvm::StringRef name);
		// the first rule of the map, or the compile time function, or null
		mlir::Operation* compileTimeFunctionNamed(llvm::StringRef name);

		// the declaration of a field of a class, or of a frame variable of an
		// action, or null
		mlir::Operation* fieldOf(mlir::Type owner, llvm::StringRef name);

		// name and type of the fields that can follow the path written at the end
		// of text, as in `Int -> Board.slots[I].`. Nothing if it is not a path.
		std::vector<std::pair<std::string, mlir::Type>> fieldsAfterPath(
				llvm::StringRef text);

		// what fits at the end of text, if that is between the braces of a class,
		// as in `Boxed<Area{padding: 15, `. These are the fields without a value,
		// or the values of a field after its name. There are none where only a
		// number or a string fits. Nothing if it is another place.
		std::optional<std::vector<LiteralSuggestion>> insideLiteral(
				llvm::StringRef text);

		private:
		class Scanner;
		struct Site;

		void collectSites();
		const std::vector<TypeMention>& inFile(llvm::StringRef file);
		mlir::Type typeNamed(llvm::StringRef name);
		mlir::Type elementOf(mlir::Type owner);
		std::vector<std::pair<std::string, mlir::Type>> fieldsOf(mlir::Type owner);
		// adds the values of a type that have a name. False if it is not known.
		bool addValuesOf(mlir::Type type, std::vector<LiteralSuggestion>& values);

		mlir::ModuleOp module;
		std::string contents;
		std::unique_ptr<mlir::rlc::ModuleBuilder> builder;
		llvm::StringMap<mlir::Operation*> names;
		llvm::StringMap<mlir::Operation*> compileTimeFunctions;
		llvm::StringMap<std::vector<Site>> sites;
		llvm::StringMap<std::vector<TypeMention>> mentions;
	};
}	 // namespace mlir::rlc::lsp
