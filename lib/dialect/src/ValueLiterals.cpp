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
#include "rlc/dialect/ValueLiterals.hpp"

#include <cctype>

#include "llvm/ADT/StringSet.h"
#include "llvm/Support/Format.h"
#include "llvm/ADT/TypeSwitch.h"
#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/Diagnostics.h"
#include "rlc/dialect/Attrs.hpp"
#include "rlc/dialect/Types.hpp"

using namespace mlir::rlc;

namespace
{
	// Checks literals. An alternative tries each of its types quietly, so the
	// checker can be asked not to report errors.
	class LiteralChecker
	{
		public:
		LiteralChecker(mlir::Location location, const LiteralLookup& lookup)
				: location(location), lookup(lookup)
		{
		}

		mlir::FailureOr<mlir::Attribute> check(
				mlir::Type expected, mlir::Attribute literal, bool report)
		{
			auto error = [&]() -> mlir::FailureOr<mlir::Attribute> {
				if (report)
				{
					std::string text;
					llvm::raw_string_ostream OS(text);
					printLiteral(OS, literal);
					mlir::emitError(location)
							<< "the value " << text << " is not a valid "
							<< prettyType(expected);
				}
				return mlir::failure();
			};
			auto *context = expected.getContext();

			if (auto alias = mlir::dyn_cast<AliasType>(expected))
				return check(alias.getUnderlying(), literal, report);

			if (auto integer = mlir::dyn_cast<IntegerType>(expected))
			{
				auto value = mlir::dyn_cast<mlir::IntegerAttr>(literal);
				if (not value or mlir::isa<mlir::BoolAttr>(literal))
					return error();
				return mlir::Attribute(mlir::IntegerAttr::get(
						mlir::IntegerType::get(context, integer.getSize()),
						value.getValue().getSExtValue()));
			}
			if (mlir::isa<FloatType>(expected))
			{
				if (auto value = mlir::dyn_cast<mlir::FloatAttr>(literal))
					return mlir::Attribute(value);
				// an integer is a float, unless an alternative has a type for it
				auto value = mlir::dyn_cast<mlir::IntegerAttr>(literal);
				if (value and not strict and not mlir::isa<mlir::BoolAttr>(literal))
					return mlir::Attribute(mlir::FloatAttr::get(
							mlir::Float64Type::get(context),
							double(value.getValue().getSExtValue())));
				return error();
			}
			if (mlir::isa<BoolType>(expected))
			{
				if (mlir::isa<mlir::BoolAttr>(literal))
					return literal;
				return error();
			}
			if (mlir::isa<StringLiteralType>(expected))
			{
				if (mlir::isa<mlir::StringAttr>(literal))
					return literal;
				return error();
			}
			if (auto array = mlir::dyn_cast<ArrayType>(expected))
			{
				auto elements = mlir::dyn_cast<mlir::ArrayAttr>(literal);
				if (not elements)
					return error();
				// Named constants retain their aliases during source-level type checking.
				auto size = array.getSize();
				while (auto alias = mlir::dyn_cast<AliasType>(size))
					size = alias.getUnderlying();
				auto length = mlir::dyn_cast<IntegerLiteralType>(size);
				if (not length)
					return error();
				if (int64_t(elements.size()) != length.getValue())
				{
					if (report)
						mlir::emitError(location)
								<< "expected " << length.getValue() << " elements for "
								<< prettyType(expected) << ", but " << elements.size()
								<< " were given";
					return mlir::failure();
				}
				llvm::SmallVector<mlir::Attribute, 4> checked;
				for (auto element : elements)
				{
					auto value = check(array.getUnderlying(), element, report);
					if (mlir::failed(value))
						return mlir::failure();
					checked.push_back(*value);
				}
				return mlir::Attribute(mlir::ArrayAttr::get(context, checked));
			}
			if (auto alternative = mlir::dyn_cast<AlternativeType>(expected))
				return checkAlternative(alternative, literal, report);
			if (auto cls = mlir::dyn_cast<ClassType>(expected))
			{
				if (auto members = lookup.enumMembers(cls))
					return checkEnum(cls, *members, literal, report);
				return checkStruct(cls, literal, report);
			}
			if (report)
				mlir::emitError(location) << "template arguments cannot hold values of "
																		 "type "
																	<< prettyType(expected);
			return mlir::failure();
		}

		private:
		mlir::FailureOr<mlir::Attribute> checkAlternative(
				AlternativeType alternative, mlir::Attribute literal, bool report)
		{
			auto *context = alternative.getContext();
			// first without turning integers into floats, so that 3 picks the Int
			// of Int | Float
			for (bool strictPass : { true, false })
			{
				llvm::SmallVector<std::pair<int64_t, mlir::Attribute>, 2> matches;
				bool wasStrict = strict;
				strict = strictPass;
				for (auto [index, type] : llvm::enumerate(alternative.getUnderlying()))
				{
					auto value = check(type, literal, false);
					if (mlir::succeeded(value))
						matches.emplace_back(index, *value);
				}
				strict = wasStrict;
				if (matches.size() == 1)
					return mlir::Attribute(mlir::ArrayAttr::get(
							context,
							{ mlir::IntegerAttr::get(
										mlir::IntegerType::get(context, 64), matches[0].first),
								matches[0].second }));
				if (matches.size() > 1)
				{
					if (report)
					{
						std::string text;
						llvm::raw_string_ostream OS(text);
						printLiteral(OS, literal);
						mlir::emitError(location)
								<< "the value " << text << " matches more than one type of "
								<< prettyType(alternative);
					}
					return mlir::failure();
				}
			}
			if (report)
			{
				std::string text;
				llvm::raw_string_ostream OS(text);
				printLiteral(OS, literal);
				mlir::emitError(location) << "the value " << text
																	<< " matches no type of "
																	<< prettyType(alternative);
			}
			return mlir::failure();
		}

		mlir::FailureOr<mlir::Attribute> checkEnum(
				ClassType cls,
				llvm::ArrayRef<llvm::StringRef> members,
				mlir::Attribute literal,
				bool report)
		{
			auto name = mlir::dyn_cast<NameLiteralAttr>(literal);
			if (not name or (not name.getQualifier().getValue().empty() and
											 name.getQualifier().getValue() != cls.getName()))
			{
				if (report)
				{
					std::string text;
					llvm::raw_string_ostream OS(text);
					printLiteral(OS, literal);
					mlir::emitError(location) << "the value " << text
																		<< " is not a member of the enum "
																		<< cls.getName();
				}
				return mlir::failure();
			}
			for (auto [index, member] : llvm::enumerate(members))
				if (member == name.getName().getValue())
					return mlir::Attribute(
							EnumValueAttr::get(cls.getContext(), name.getName(), index));
			if (report)
			{
				auto diagnostic = mlir::emitError(location)
													<< "the enum " << cls.getName()
													<< " has no member " << name.getName().getValue()
													<< ", its members are:";
				for (auto member : members)
					diagnostic << " " << member;
			}
			return mlir::failure();
		}

		mlir::FailureOr<mlir::Attribute> checkStruct(
				ClassType cls, mlir::Attribute literal, bool report)
		{
			auto *context = cls.getContext();
			auto structLiteral = mlir::dyn_cast<StructLiteralAttr>(literal);
			auto named = structLiteral
											 ? lookup.type(structLiteral.getTypeName().getValue())
											 : mlir::Type();
			while (auto alias = mlir::dyn_cast_or_null<AliasType>(named))
				named = alias.getUnderlying();
			auto namedClass = mlir::dyn_cast_or_null<ClassType>(named);
			if (not namedClass or namedClass.getName() != cls.getName())
			{
				if (report)
				{
					std::string text;
					llvm::raw_string_ostream OS(text);
					printLiteral(OS, literal);
					mlir::emitError(location) << "the value " << text
																		<< " is not a valid " << cls.getName()
																		<< ", write it as " << cls.getName()
																		<< "{...}";
				}
				return mlir::failure();
			}
			if (not cls.isInitialized())
			{
				if (report)
					mlir::emitError(location)
							<< "the fields of " << cls.getName() << " are not known yet";
				return mlir::failure();
			}

			auto members = cls.getMembers();
			auto names = structLiteral.getNames();
			auto values = structLiteral.getValues();
			llvm::SmallVector<mlir::Attribute, 4> fields(members.size());

			bool positional = llvm::all_of(names, [](mlir::Attribute name) {
				return mlir::cast<mlir::StringAttr>(name).getValue().empty();
			});
			bool allNamed = llvm::all_of(names, [](mlir::Attribute name) {
				return not mlir::cast<mlir::StringAttr>(name).getValue().empty();
			});
			if (not positional and not allNamed)
			{
				if (report)
					mlir::emitError(location)
							<< "the fields of a " << cls.getName()
							<< " are given either all by name or all in order";
				return mlir::failure();
			}
			if (positional and values.size() > members.size())
			{
				if (report)
					mlir::emitError(location)
							<< cls.getName() << " has " << members.size() << " fields, but "
							<< values.size() << " values were given";
				return mlir::failure();
			}

			for (auto [index, value] : llvm::enumerate(values))
			{
				size_t field = index;
				if (not positional)
				{
					auto name = mlir::cast<mlir::StringAttr>(names[index]).getValue();
					auto found = llvm::find_if(members, [&](ClassFieldAttr member) {
						return member.getName() == name;
					});
					if (found == members.end())
					{
						if (report)
						{
							auto diagnostic = mlir::emitError(location)
																<< cls.getName() << " has no field named "
																<< name << ", its fields are:";
							for (auto member : members)
								diagnostic << " " << member.getName();
						}
						return mlir::failure();
					}
					field = found - members.begin();
					if (fields[field] != nullptr)
					{
						if (report)
							mlir::emitError(location)
									<< "the field " << name << " of " << cls.getName()
									<< " is given twice";
						return mlir::failure();
					}
				}
				auto checked = check(members[field].getType(), value, report);
				if (mlir::failed(checked))
					return mlir::failure();
				fields[field] = *checked;
			}

			for (auto [index, field] : llvm::enumerate(fields))
			{
				if (field != nullptr)
					continue;
				auto value = defaultValue(members[index].getType(), lookup);
				if (mlir::failed(value))
				{
					if (report)
						mlir::emitError(location)
								<< "the field " << members[index].getName() << " of "
								<< cls.getName() << " has no default value, give it one";
					return mlir::failure();
				}
				field = *value;
			}
			return mlir::Attribute(mlir::ArrayAttr::get(context, fields));
		}

		mlir::Location location;
		const LiteralLookup& lookup;
		// integers are not accepted as floats
		bool strict = false;
	};

	void printString(llvm::raw_ostream& OS, llvm::StringRef text)
	{
		OS << '"';
		for (char c : text)
		{
			if (c == '"' or c == '\\')
				OS << '\\' << c;
			else if (c == '\n')
				OS << "\\n";
			else if (c == '\t')
				OS << "\\t";
			else
				OS << c;
		}
		OS << '"';
	}

	void printFloat(llvm::raw_ostream& OS, mlir::FloatAttr value)
	{
		llvm::SmallString<16> text;
		// the shortest digits that read back as the same number, without an
		// exponent, which the parser does not read
		value.getValue().toString(text, 0, 400);
		OS << text;
		if (llvm::StringRef(text).find_first_of(".eEni") == llvm::StringRef::npos)
			OS << ".0";
	}
}	 // namespace

bool mlir::rlc::isValueLiteralType(mlir::Type type, const LiteralLookup& lookup)
{
	if (auto alias = mlir::dyn_cast<AliasType>(type))
		return isValueLiteralType(alias.getUnderlying(), lookup);
	if (mlir::isa<IntegerType, FloatType, BoolType, StringLiteralType>(type))
		return true;
	if (auto array = mlir::dyn_cast<ArrayType>(type))
		// the size can be an Int parameter declared before, as in
		// cls<Int N, Face[N] Faces>
		return mlir::isa<IntegerLiteralType, TemplateParameterType>(
							 array.getSize()) and
					 isValueLiteralType(array.getUnderlying(), lookup);
	if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
		return llvm::all_of(alternative.getUnderlying(), [&](mlir::Type type) {
			return isValueLiteralType(type, lookup);
		});
	// the fields of classes are checked when a value is written
	return mlir::isa<ClassType>(type);
}

mlir::FailureOr<mlir::Type> mlir::rlc::checkValueLiteral(
		mlir::Location location,
		mlir::Type expected,
		mlir::Type literal,
		const LiteralLookup& lookup)
{
	auto *context = expected.getContext();
	mlir::Attribute written;
	if (auto integer = mlir::dyn_cast<IntegerLiteralType>(literal))
		written = mlir::IntegerAttr::get(
				mlir::IntegerType::get(context, 64), integer.getValue());
	else if (auto unchecked = mlir::dyn_cast<UncheckedValueLiteralType>(literal))
		written = unchecked.getLiteral();
	else if (auto value = mlir::dyn_cast<ValueLiteralType>(literal))
	{
		if (value.getValueType() == expected)
			return literal;
		std::string text;
		llvm::raw_string_ostream OS(text);
		printValue(OS, value.getValueType(), value.getValue());
		return mlir::emitError(location) << "the value " << text << " is a "
																		 << prettyType(value.getValueType())
																		 << ", not a " << prettyType(expected);
	}
	else
		return mlir::emitError(location) << "expected a value of type "
																		 << prettyType(expected) << ", not the type "
																		 << prettyType(literal);

	LiteralChecker checker(location, lookup);
	auto checked = checker.check(expected, written, true);
	if (mlir::failed(checked))
		return mlir::failure();
	if (auto integer = mlir::dyn_cast<IntegerType>(expected);
			integer and integer.getSize() == 64)
		return mlir::Type(IntegerLiteralType::get(
				context, mlir::cast<mlir::IntegerAttr>(*checked).getInt()));
	return mlir::Type(ValueLiteralType::get(context, expected, *checked));
}

mlir::FailureOr<mlir::Attribute> mlir::rlc::defaultValue(
		mlir::Type type, const LiteralLookup& lookup)
{
	auto *context = type.getContext();
	if (auto alias = mlir::dyn_cast<AliasType>(type))
		return defaultValue(alias.getUnderlying(), lookup);
	if (auto integer = mlir::dyn_cast<IntegerType>(type))
		return mlir::Attribute(mlir::IntegerAttr::get(
				mlir::IntegerType::get(context, integer.getSize()), 0));
	if (mlir::isa<FloatType>(type))
		return mlir::Attribute(
				mlir::FloatAttr::get(mlir::Float64Type::get(context), 0.0));
	if (mlir::isa<BoolType>(type))
		return mlir::Attribute(mlir::BoolAttr::get(context, false));
	if (mlir::isa<StringLiteralType>(type))
		return mlir::Attribute(mlir::StringAttr::get(context, ""));
	if (auto array = mlir::dyn_cast<ArrayType>(type))
	{
		if (not mlir::isa<IntegerLiteralType>(array.getSize()))
			return mlir::failure();
		auto element = defaultValue(array.getUnderlying(), lookup);
		if (mlir::failed(element))
			return mlir::failure();
		llvm::SmallVector<mlir::Attribute, 4> elements(
				array.getArraySize(), *element);
		return mlir::Attribute(mlir::ArrayAttr::get(context, elements));
	}
	// an alternative starts as its first type
	if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
	{
		auto first = defaultValue(alternative.getUnderlying().front(), lookup);
		if (mlir::failed(first))
			return mlir::failure();
		return mlir::Attribute(mlir::ArrayAttr::get(
				context,
				{ mlir::IntegerAttr::get(mlir::IntegerType::get(context, 64), 0),
					*first }));
	}
	if (auto cls = mlir::dyn_cast<ClassType>(type))
	{
		if (auto members = lookup.enumMembers(cls))
			return mlir::Attribute(EnumValueAttr::get(
					context, mlir::StringAttr::get(context, members->front()), 0));
		if (not cls.isInitialized())
			return mlir::failure();
		llvm::SmallVector<mlir::Attribute, 4> fields;
		for (auto member : cls.getMembers())
		{
			auto field = defaultValue(member.getType(), lookup);
			if (mlir::failed(field))
				return mlir::failure();
			fields.push_back(*field);
		}
		return mlir::Attribute(mlir::ArrayAttr::get(context, fields));
	}
	return mlir::failure();
}

bool mlir::rlc::isDefaultValue(mlir::Type type, mlir::Attribute value)
{
	if (auto alias = mlir::dyn_cast<AliasType>(type))
		return isDefaultValue(alias.getUnderlying(), value);
	if (auto member = mlir::dyn_cast<EnumValueAttr>(value))
		return member.getIndex() == 0;
	if (auto boolean = mlir::dyn_cast<mlir::BoolAttr>(value))
		return not boolean.getValue();
	if (auto integer = mlir::dyn_cast<mlir::IntegerAttr>(value))
		return integer.getValue().isZero();
	if (auto real = mlir::dyn_cast<mlir::FloatAttr>(value))
		return real.getValue().isPosZero();
	if (auto string = mlir::dyn_cast<mlir::StringAttr>(value))
		return string.getValue().empty();
	auto elements = mlir::cast<mlir::ArrayAttr>(value);
	if (auto array = mlir::dyn_cast<ArrayType>(type))
		return llvm::all_of(elements, [&](mlir::Attribute element) {
			return isDefaultValue(array.getUnderlying(), element);
		});
	if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
		return mlir::cast<mlir::IntegerAttr>(elements[0]).getInt() == 0 and
					 isDefaultValue(alternative.getUnderlying()[0], elements[1]);
	auto cls = mlir::cast<ClassType>(type);
	return llvm::all_of(
			llvm::zip(cls.getMembers(), elements), [&](auto pair) {
				auto [member, field] = pair;
				return isDefaultValue(member.getType(), field);
			});
}

mlir::Attribute mlir::rlc::valueToLiteral(
		mlir::Type type, mlir::Attribute value, bool omitDefaults, bool qualifyEnums)
{
	auto* context = value.getContext();
	if (auto alias = mlir::dyn_cast<AliasType>(type))
		return valueToLiteral(
				alias.getUnderlying(), value, omitDefaults, qualifyEnums);
	if (auto enumValue = mlir::dyn_cast<EnumValueAttr>(value))
	{
		// enums are classes named after the enum
		auto enumName = qualifyEnums ? mlir::cast<ClassType>(type).getName() : "";
		return NameLiteralAttr::get(
				context, mlir::StringAttr::get(context, enumName), enumValue.getName());
	}
	if (not mlir::isa<mlir::ArrayAttr>(value))
		return value;

	auto elements = mlir::cast<mlir::ArrayAttr>(value);
	if (auto array = mlir::dyn_cast<ArrayType>(type))
	{
		llvm::SmallVector<mlir::Attribute, 4> literals;
		for (auto element : elements)
			literals.push_back(
					valueToLiteral(
					array.getUnderlying(), element, omitDefaults, qualifyEnums));
		return mlir::ArrayAttr::get(context, literals);
	}
	if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
	{
		auto index = mlir::cast<mlir::IntegerAttr>(elements[0]).getInt();
		return valueToLiteral(
				alternative.getUnderlying()[index],
				elements[1],
				omitDefaults,
				qualifyEnums);
	}
	auto cls = mlir::cast<ClassType>(type);
	llvm::SmallVector<mlir::Attribute, 4> names;
	llvm::SmallVector<mlir::Attribute, 4> literals;
	for (auto [member, field] : llvm::zip(cls.getMembers(), elements))
	{
		if (omitDefaults and isDefaultValue(member.getType(), field))
			continue;
		names.push_back(mlir::StringAttr::get(context, member.getName()));
		literals.push_back(
				valueToLiteral(member.getType(), field, omitDefaults, qualifyEnums));
	}
	return StructLiteralAttr::get(
			context,
			mlir::StringAttr::get(context, cls.getName()),
			mlir::ArrayAttr::get(context, names),
			mlir::ArrayAttr::get(context, literals));
}

mlir::Attribute mlir::rlc::renameInLiteral(
		mlir::Attribute literal, llvm::StringRef oldName, llvm::StringRef newName)
{
	auto* context = literal.getContext();
	auto renamed = [&](mlir::StringAttr name) {
		return name.getValue() == oldName ? mlir::StringAttr::get(context, newName)
																			: name;
	};
	if (auto name = mlir::dyn_cast<NameLiteralAttr>(literal))
		return NameLiteralAttr::get(
				context, renamed(name.getQualifier()), name.getName());
	if (auto structLiteral = mlir::dyn_cast<StructLiteralAttr>(literal))
		return StructLiteralAttr::get(
				context,
				renamed(structLiteral.getTypeName()),
				structLiteral.getNames(),
				mlir::cast<mlir::ArrayAttr>(
						renameInLiteral(structLiteral.getValues(), oldName, newName)));
	if (auto array = mlir::dyn_cast<mlir::ArrayAttr>(literal))
	{
		llvm::SmallVector<mlir::Attribute, 4> elements;
		for (auto element : array)
			elements.push_back(renameInLiteral(element, oldName, newName));
		return mlir::ArrayAttr::get(context, elements);
	}
	return literal;
}

void mlir::rlc::printValue(
		llvm::raw_ostream& OS,
		mlir::Type type,
		mlir::Attribute value,
		bool omitDefaults)
{
	printLiteral(OS, valueToLiteral(type, value, omitDefaults));
}

void mlir::rlc::printLiteral(llvm::raw_ostream& OS, mlir::Attribute literal)
{
	if (auto boolean = mlir::dyn_cast<mlir::BoolAttr>(literal))
	{
		OS << (boolean.getValue() ? "true" : "false");
		return;
	}
	if (auto integer = mlir::dyn_cast<mlir::IntegerAttr>(literal))
	{
		OS << integer.getValue().getSExtValue();
		return;
	}
	if (auto real = mlir::dyn_cast<mlir::FloatAttr>(literal))
		return printFloat(OS, real);
	if (auto string = mlir::dyn_cast<mlir::StringAttr>(literal))
		return printString(OS, string.getValue());
	if (auto name = mlir::dyn_cast<NameLiteralAttr>(literal))
	{
		if (not name.getQualifier().getValue().empty())
			OS << name.getQualifier().getValue() << "::";
		OS << name.getName().getValue();
		return;
	}
	if (auto structLiteral = mlir::dyn_cast<StructLiteralAttr>(literal))
	{
		OS << structLiteral.getTypeName().getValue() << "{";
		llvm::interleaveComma(
				llvm::zip(structLiteral.getNames(), structLiteral.getValues()),
				OS,
				[&](auto pair) {
					auto [name, value] = pair;
					auto text = mlir::cast<mlir::StringAttr>(name).getValue();
					if (not text.empty())
						OS << text << ": ";
					printLiteral(OS, value);
				});
		OS << "}";
		return;
	}
	OS << "[";
	llvm::interleaveComma(
			mlir::cast<mlir::ArrayAttr>(literal), OS, [&](mlir::Attribute element) {
				printLiteral(OS, element);
			});
	OS << "]";
}

void mlir::rlc::mangleValue(
		llvm::raw_ostream& OS, mlir::Type type, mlir::Attribute value)
{
	std::string text;
	llvm::raw_string_ostream printed(text);
	printValue(printed, type, value);
	// T separates the arguments of mangled template types, so it is escaped
	// like the characters that cannot appear in names. The spaces printValue
	// writes after commas are escaped too, so that "a " and "a" differ.
	OS << "v";
	for (unsigned char c : text)
	{
		if (std::isalnum(c) and c != 'T')
			OS << c;
		else
			OS << "_" << llvm::format_hex_no_prefix(c, 2);
	}
}

void mlir::rlc::collectLiteralTypeNames(
		mlir::Attribute literal, llvm::SmallVectorImpl<llvm::StringRef>& out)
{
	if (auto name = mlir::dyn_cast<NameLiteralAttr>(literal))
	{
		if (not name.getQualifier().getValue().empty())
			out.push_back(name.getQualifier().getValue());
		return;
	}
	if (auto structLiteral = mlir::dyn_cast<StructLiteralAttr>(literal))
	{
		out.push_back(structLiteral.getTypeName().getValue());
		for (auto value : structLiteral.getValues())
			collectLiteralTypeNames(value, out);
		return;
	}
	if (auto elements = mlir::dyn_cast<mlir::ArrayAttr>(literal))
		for (auto element : elements)
			collectLiteralTypeNames(element, out);
}

bool mlir::rlc::containsUncheckedLiteral(mlir::Type type)
{
	bool found = false;
	type.walk([&](UncheckedValueLiteralType) { found = true; });
	return found;
}

static llvm::SmallVector<mlir::Type, 4> zipWritten(
		llvm::ArrayRef<mlir::Type> written, llvm::ArrayRef<mlir::Type> checked)
{
	llvm::SmallVector<mlir::Type, 4> out(checked.begin(), checked.end());
	if (written.size() != checked.size())
		return out;
	for (auto [index, pair] : llvm::enumerate(llvm::zip(written, checked)))
		out[index] =
				mlir::rlc::withWrittenLiterals(std::get<0>(pair), std::get<1>(pair));
	return out;
}

mlir::Type mlir::rlc::withWrittenLiterals(mlir::Type written, mlir::Type checked)
{
	using namespace mlir::rlc;
	if (written == nullptr or checked == nullptr or
			not containsUncheckedLiteral(written))
		return checked;
	auto* context = checked.getContext();

	if (mlir::isa<UncheckedValueLiteralType>(written))
		return mlir::isa<ValueLiteralType, IntegerLiteralType>(checked) ? written
																																		: checked;

	if (auto use = mlir::dyn_cast<ScalarUseType>(written))
	{
		auto noSize = IntegerLiteralType::get(context, 0);
		if (use.getSize() != noSize)
		{
			auto array = mlir::dyn_cast<ArrayType>(checked);
			if (not array)
				return checked;
			mlir::Type element =
					use.getUnderlying() != nullptr
							? use.getUnderlying()
							: ScalarUseType::get(
										context,
										nullptr,
										use.getReadType(),
										noSize,
										use.getExplicitTemplateParameters());
			return ArrayType::get(
					context,
					withWrittenLiterals(element, array.getUnderlying()),
					withWrittenLiterals(use.getSize(), array.getSize()));
		}
		if (use.getUnderlying() != nullptr)
			return withWrittenLiterals(use.getUnderlying(), checked);

		if (auto cls = mlir::dyn_cast<ClassType>(checked))
			return ClassType::getIdentified(
					context,
					cls.getName(),
					zipWritten(
							use.getExplicitTemplateParameters(),
							cls.getExplicitTemplateParameters()));
		if (auto alias = mlir::dyn_cast<AliasType>(checked))
			return AliasType::get(
					alias.getName(),
					alias.getUnderlying(),
					zipWritten(
							use.getExplicitTemplateParameters(),
							alias.getExplicitTemplateParameters()));
		if (auto trait = mlir::dyn_cast<TraitMetaType>(checked))
		{
			// the last parameter is the type that has the trait, never written
			auto parameters = zipWritten(
					use.getExplicitTemplateParameters(),
					trait.getTemplateParameters().drop_back());
			parameters.push_back(trait.getTemplateParameters().back());
			return TraitMetaType::get(
					context,
					trait.getName(),
					parameters,
					trait.getRequestedFunctionTypes(),
					trait.getRequestedFunctionNames(),
					trait.getRequestedFunctionArgNames());
		}
		return checked;
	}

	if (auto alternative = mlir::dyn_cast<AlternativeType>(written))
		if (auto checkedAlternative = mlir::dyn_cast<AlternativeType>(checked))
			return AlternativeType::get(
					context,
					zipWritten(
							alternative.getUnderlying(), checkedAlternative.getUnderlying()),
					checkedAlternative.getName());

	if (auto function = mlir::dyn_cast<mlir::FunctionType>(written))
		if (auto checkedFunction = mlir::dyn_cast<mlir::FunctionType>(checked))
			return mlir::FunctionType::get(
					context,
					zipWritten(function.getInputs(), checkedFunction.getInputs()),
					zipWritten(function.getResults(), checkedFunction.getResults()));

	if (auto expansion = mlir::dyn_cast<PackExpansionType>(written))
		if (auto checkedExpansion = mlir::dyn_cast<PackExpansionType>(checked))
			return PackExpansionType::get(
					context,
					withWrittenLiterals(
							expansion.getPattern(), checkedExpansion.getPattern()));

	if (auto call = mlir::dyn_cast<TypeCallType>(written))
		if (auto checkedCall = mlir::dyn_cast<TypeCallType>(checked))
			return TypeCallType::get(
					context,
					checkedCall.getName(),
					zipWritten(call.getArguments(), checkedCall.getArguments()),
					checkedCall.getResult());

#define RLC_WRAPPER(Kind)                                                      \
	if (auto wrapper = mlir::dyn_cast<Kind>(written))                            \
		if (auto checkedWrapper = mlir::dyn_cast<Kind>(checked))                   \
			return Kind::get(                                                        \
					withWrittenLiterals(                                                 \
							wrapper.getUnderlying(), checkedWrapper.getUnderlying()));
	RLC_WRAPPER(ReferenceType)
	RLC_WRAPPER(FrameType)
	RLC_WRAPPER(ContextType)
	RLC_WRAPPER(OwningPtrType)
#undef RLC_WRAPPER
	return checked;
}
