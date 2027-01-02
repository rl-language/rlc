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
#include "llvm/ADT/StringSet.h"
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

	// What a class or a function accepts as one of its template arguments.
	struct TemplateArgument
	{
		enum class Kind
		{
			// a type that implements the trait
			type,
			// a value of valueType
			value,
			// a function
			function
		};
		Kind kind;
		// the name of a trait, or Exactly<Name>. Empty if any type fits.
		std::string trait;
		mlir::Type valueType;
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

		// what fits at the end of text, if that is a template argument of a class
		// or of a call, as in `Boxed<Area{padding: 15}, `. Nothing if it is another
		// place, or if the class accepts any type there.
		std::optional<TemplateArgument> templateArgumentAfter(llvm::StringRef text);

		// The keyword before the template parameters that text ends in, as fun in
		// `fun<Int N, De`. Nothing if it is another place, or if only the name of
		// the parameter can follow, as in `fun<Deck T`.
		std::optional<llvm::StringRef> declaresParameterOf(llvm::StringRef text);

		// the traits that a template parameter can ask for, sorted. Those with
		// arguments, as in Deck<Int> T, only if withArguments.
		std::vector<std::string> traitNames(bool withArguments);

		// Whether a class or alias may implement the trait of argument. This only
		// reads what is written, since a program that is being edited often has
		// an error and is not checked. It is true when that does not tell.
		bool mayImplement(llvm::StringRef type, const TemplateArgument& argument);

		// The same for what a map or a compile time function gives.
		bool mayGive(llvm::StringRef map, const TemplateArgument& argument);

		// the name at the start of a type, without its aliases, or an empty string
		std::string headOf(mlir::Type type);

		// adds the values of a type that have a name. False if it is not known.
		bool addValuesOf(mlir::Type type, std::vector<LiteralSuggestion>& values);

		private:
		class Scanner;
		struct Site;

		void collectSites();
		const std::vector<TypeMention>& inFile(llvm::StringRef file);
		mlir::Type typeNamed(llvm::StringRef name);
		mlir::Type elementOf(mlir::Type owner);
		std::vector<std::pair<std::string, mlir::Type>> fieldsOf(mlir::Type owner);
		bool mayImplement(llvm::StringRef type, llvm::StringRef trait, int depth);
		std::optional<TemplateArgument> templateArgumentAt(
				llvm::ArrayRef<mlir::Attribute> parameters,
				size_t index,
				mlir::Type cls);

		// a function of a trait, or one that may implement it
		struct Signature
		{
			std::vector<mlir::Type> inputs;
			mlir::ArrayAttr templateParameters;
		};
		void collectSignatures();
		void collectUnreadFunctions();

		mlir::ModuleOp module;
		std::string contents;
		std::unique_ptr<mlir::rlc::ModuleBuilder> builder;
		llvm::StringMap<mlir::Operation*> names;
		llvm::StringMap<mlir::Operation*> compileTimeFunctions;
		llvm::StringMap<std::vector<Signature>> signatures;
		// The parser stops at the first error. These are the functions written
		// after it, with the types of their arguments. An empty name is any type.
		llvm::StringMap<llvm::StringSet<>> unreadFunctions;
		// trait to its functions. The last template parameter is the type.
		struct Trait
		{
			std::string parameter;
			std::vector<std::pair<std::string, Signature>> functions;
			// it has more parameters, as Value in trait<Value, T>
			bool hasArguments = false;
		};
		llvm::StringMap<Trait> traits;
		// those written after the first error, and if they have more parameters
		llvm::StringMap<bool> unreadTraits;
		llvm::StringSet<> actionTypes;
		// the functions that those have
		llvm::StringSet<> actionMembers;
		bool hasSignatures = false;
		llvm::StringMap<std::vector<Site>> sites;
		llvm::StringMap<std::vector<TypeMention>> mentions;
	};
}	 // namespace mlir::rlc::lsp
