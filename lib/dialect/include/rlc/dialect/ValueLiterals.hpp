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

#include <functional>
#include <optional>

#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/raw_ostream.h"
#include "mlir/IR/Attributes.h"
#include "mlir/IR/Location.h"
#include "mlir/IR/Types.h"
#include "mlir/Support/LogicalResult.h"

// Values used as template arguments, as in Grid<3> or
// Cell<[Face{text: "X", color: red}]>. The parser keeps what was written in an
// UncheckedValueLiteralType; the template that receives it checks it against
// the type of its parameter and replaces it with an IntegerLiteralType or a
// ValueLiteralType.
namespace mlir::rlc
{
	class ClassType;

	// what checking a literal needs to know about the program
	struct LiteralLookup
	{
		// the type declared with a name, or null
		std::function<mlir::Type(llvm::StringRef)> type;
		// the members of the enum a class was declared from, or nothing when the
		// class is not an enum
		std::function<std::optional<llvm::SmallVector<llvm::StringRef, 4>>(
				mlir::rlc::ClassType)>
				enumMembers;
	};

	// whether template parameters can receive values of this type
	bool isValueLiteralType(mlir::Type type, const LiteralLookup& lookup);

	// checks a literal, an IntegerLiteralType or an UncheckedValueLiteralType,
	// against the type of the value parameter that receives it, and returns the
	// IntegerLiteralType or ValueLiteralType holding its value. Errors are
	// reported at location.
	mlir::FailureOr<mlir::Type> checkValueLiteral(
			mlir::Location location,
			mlir::Type expected,
			mlir::Type literal,
			const LiteralLookup& lookup);

	// the value a variable of this type holds before it is assigned, as an
	// attribute in the form of ValueLiteralType
	mlir::FailureOr<mlir::Attribute> defaultValue(
			mlir::Type type, const LiteralLookup& lookup);

	// writes a checked value, giving the fields of classes by name, in a form
	// the parser reads back. With omitDefaults, as in dumps, errors and the
	// formatter, fields that hold their default value are left out; names of
	// instantiated templates give every field.
	void printValue(
			llvm::raw_ostream& OS,
			mlir::Type type,
			mlir::Attribute value,
			bool omitDefaults = false);
	// the literal that writes a checked value, as printValue prints it. With
	// qualifyEnums, members of enums are written as Enum::member.
	mlir::Attribute valueToLiteral(
			mlir::Type type,
			mlir::Attribute value,
			bool omitDefaults = false,
			bool qualifyEnums = false);
	// a literal with the class and enum names equal to oldName replaced
	mlir::Attribute renameInLiteral(
			mlir::Attribute literal, llvm::StringRef oldName, llvm::StringRef newName);
	// whether a value is the one a variable of its type starts with
	bool isDefaultValue(mlir::Type type, mlir::Attribute value);
	// writes a literal as it was written
	void printLiteral(llvm::raw_ostream& OS, mlir::Attribute literal);
	// writes a value using only letters, digits and underscores, for the
	// names of the types and functions instantiated with it
	void mangleValue(llvm::raw_ostream& OS, mlir::Type type, mlir::Attribute value);

	// whether a type as parsed holds value literals
	bool containsUncheckedLiteral(mlir::Type type);
	// the checked type with the values in it replaced by the literals of the
	// type as parsed, so that it prints as written. The result is only for
	// printing.
	mlir::Type withWrittenLiterals(mlir::Type written, mlir::Type checked);

	// the names of the types a literal names, such as the classes of its struct
	// literals and the enums of its qualified members
	void collectLiteralTypeNames(
			mlir::Attribute literal, llvm::SmallVectorImpl<llvm::StringRef>& out);
}	 // namespace mlir::rlc
