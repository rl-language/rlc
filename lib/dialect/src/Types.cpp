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
#include "rlc/dialect/Types.hpp"

#include "TemplateArguments.hpp"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/TypeSwitch.h"
#include "mlir/AsmParser/AsmParser.h"
#include "mlir/AsmParser/AsmParserState.h"
#include "mlir/AsmParser/CodeComplete.h"
#include "mlir/IR/OpDefinition.h"
#include "mlir/IR/OpImplementation.h"
#include "mlir/IR/StorageUniquerSupport.h"
#include "mlir/Parser/Parser.h"
#include "rlc/dialect/Dialect.h"
#include "rlc/dialect/OverloadResolver.hpp"
#include "rlc/dialect/SymbolTable.h"
#include "rlc/dialect/TemplateActions.hpp"
#include "rlc/dialect/TypeStorage.hpp"
#include "rlc/dialect/ValueLiterals.hpp"
#include "rlc/utils/IRange.hpp"

#define GET_TYPEDEF_CLASSES
#include "Types.inc"

void mlir::rlc::RLCDialect::registerTypes()
{
	addTypes<
			ClassType,
#define GET_TYPEDEF_LIST
#include "Types.inc"
			>();
}

using namespace mlir::rlc;

ClassType ClassType::getIdentified(
		MLIRContext *context,
		StringRef name,
		ArrayRef<Type> explicitTemplateParameters)
{
	for (auto type : explicitTemplateParameters)
		assert(not mlir::isa<mlir::rlc::UnknownType>(type));
	return Base::get(
			context, StructTypeStorage::KeyTy(name, explicitTemplateParameters));
}

ClassType ClassType::getNewIdentified(
		MLIRContext *context,
		StringRef name,
		ArrayRef<mlir::rlc::ClassFieldAttr> fields,
		ArrayRef<Type> explicitTemplateParameters)
{
	std::string stringName = name.str();
	unsigned counter = 0;
	do
	{
		auto type = ClassType::getIdentified(
				context, stringName, explicitTemplateParameters);
		if (type.isInitialized() || failed(type.setBody(fields)))
		{
			counter += 1;
			stringName = (Twine(name) + "." + std::to_string(counter)).str();
			continue;
		}
		return type;
	} while (true);
}

mlir::LogicalResult ClassType::setBody(
		ArrayRef<mlir::rlc::ClassFieldAttr> fields)
{
	return Base::mutate(fields);
}

bool ClassType::isInitialized() const { return getImpl()->isInitialized(); }
llvm::StringRef ClassType::getName() const
{
	return getImpl()->getIdentifier();
}
llvm::ArrayRef<mlir::rlc::ClassFieldAttr> ClassType::getMembers() const
{
	return getImpl()->getFields();
}

llvm::ArrayRef<mlir::Type> ClassType::getExplicitTemplateParameters() const
{
	return getImpl()->getExplicitTemplateParameters();
}

mlir::LogicalResult ClassType::verify(
		function_ref<InFlightDiagnostic()>, StructTypeStorage::KeyTy &)
{
	return success();
}

mlir::LogicalResult ClassType::verify(
		function_ref<InFlightDiagnostic()> emitError, ArrayRef<Type> types)
{
	return success();
}

void ClassType::walkImmediateSubElements(
		function_ref<void(Attribute)> walkAttrsFn,
		function_ref<void(Type)> walkTypesFn) const
{
	for (auto attr : getMembers())
		walkAttrsFn(attr);

	for (Type type : getExplicitTemplateParameters())
		walkTypesFn(type);
}

StructTypeStorage::Key
mlir::AttrTypeSubElementHandler<StructTypeStorage::Key>::rebuild(
		llvm::StringRef name,
		ArrayRef<Type> replTypes,
		ArrayRef<Attribute> replAttrs)
{
	// Keep class identity and the field layout in sync when replacing a pack.
	llvm::SmallVector<mlir::Type> arguments;
	for (auto arg : replTypes)
	{
		if (auto pack = mlir::dyn_cast<TypePackType>(arg))
			llvm::append_range(arguments, pack.getElements());
		else
			arguments.push_back(arg);
	}

	llvm::SmallVector<mlir::rlc::ClassFieldAttr> fields;
	for (auto attr : replAttrs)
	{
		auto field = mlir::cast<mlir::rlc::ClassFieldAttr>(attr);
		if (auto pack = mlir::dyn_cast<TypePackType>(field.getType()))
		{
			for (auto [i, element] : llvm::enumerate(pack.getElements()))
				fields.push_back(
						ClassFieldAttr::get(
								(field.getName() + "_" + llvm::Twine(i)).str(), element));
		}
		else
			fields.push_back(field);
	}
	return StructTypeStorage::Key(name, arguments, fields);
}

ClassType ClassType::get(
		MLIRContext *context, const StructTypeStorage::Key &key)
{
	auto &templates = context->getLoadedDialect<RLCDialect>()->actionTemplates;
	if (not templates.functions.contains(key.name))
		return Base::get(context, key);

	// Round<Draft> is DraftRound once act draft_round -> DraftRound =
	// round<Draft> declares it
	auto type = ClassType::getIdentified(
			context, key.name, key.explicitTemplateParameters);
	if (auto copy = actionTemplateCopy(type))
		return mlir::cast<ClassType>(copy);
	if (type.isInitialized())
		return type;
	if (not key.isInitialized())
		templates.withoutMembers.push_back(type);
	else if (type.setBody(key.getFields()).failed())
		llvm_unreachable("the frame already has other members");
	return type;
}

mlir::Type ClassType::parse(mlir::AsmParser &parser)
{
	if (parser.parseLess())
		return mlir::Type();

	std::string name;
	auto res = parser.parseKeywordOrString(&name);
	if (res.failed())
	{
		parser.emitError(
				parser.getCurrentLocation(), "failed to parse Class type nam");
		return {};
	}

	llvm::SmallVector<mlir::Type, 2> templateParameters;
	if (parser.parseOptionalLess().succeeded())
	{
		while (parser.parseOptionalGreater().failed())
		{
			mlir::Type type;
			if (parser.parseType(type).failed())
			{
				parser.emitError(
						parser.getCurrentLocation(),
						"failed to parse Class template parameter");
				return {};
			}
			templateParameters.push_back(type);
			if (parser.parseComma().failed())
				return {};
		}
	}

	auto toReturn =
			ClassType::getIdentified(parser.getContext(), name, templateParameters);

	llvm::SmallVector<mlir::rlc::ClassFieldAttr, 2> inners;

	if (parser.parseLBrace().succeeded())
	{
		while (parser.parseOptionalRBrace().failed())
		{
			mlir::Attribute field;
			if (parser.parseAttribute(field).failed())
			{
				parser.emitError(
						parser.getCurrentLocation(), "failed to parse class member");
				return {};
			}

			res = parser.parseComma();
			if (res.failed())
			{
				parser.emitError(
						parser.getCurrentLocation(),
						"expected comma after field declaration");
				return {};
			}

			inners.push_back(mlir::cast<mlir::rlc::ClassFieldAttr>(field));
		}
	}

	if (toReturn.setBody(inners).failed())
	{
		parser.emitError(
				parser.getCurrentLocation(),
				"failed to set Class sub types, it was already defined");
		return {};
	}

	if (parser.parseGreater().failed())
		return Type();
	return toReturn;
}

mlir::Type ClassType::print(mlir::AsmPrinter &p) const
{
	p << getMnemonic();
	p << "<";
	p.printKeywordOrString(getName());
	if (not getExplicitTemplateParameters().empty())
	{
		p << "<";
		size_t counter = 0;
		for (auto type : getExplicitTemplateParameters())
		{
			p.printType(type);
			if (counter++ != getExplicitTemplateParameters().size())
				p << ", ";
		}

		p << ">";
	}
	if (not isInitialized())
	{
		p << ">";
		return *this;
	}
	p << " {";
	for (auto member : getMembers())
	{
		p.printAttribute(member);
		p << ", ";
	}

	p << "}>";
	return *this;
}

/// Parse a type registered to this dialect.
::mlir::Type RLCDialect::parseType(::mlir::DialectAsmParser &parser) const
{
	::llvm::SMLoc typeLoc = parser.getCurrentLocation();
	::llvm::StringRef mnemonic;
	::mlir::Type genType;
	auto parseResult = generatedTypeParser(parser, &mnemonic, genType);
	if (parseResult.has_value())
		return genType;

	if (mnemonic == ClassType::getMnemonic())
	{
		return ClassType::parse(parser);
	}

	parser.emitError(typeLoc) << "unknown  type `" << mnemonic << "` in dialect `"
														<< getNamespace() << "`";
	return {};
}
/// Print a type registered to this dialect.
void RLCDialect::printType(
		::mlir::Type type, ::mlir::DialectAsmPrinter &printer) const
{
	if (::mlir::succeeded(generatedTypePrinter(type, printer)))
		return;
	if (auto casted = mlir::dyn_cast<ClassType>(type))
	{
		casted.print(printer);
		return;
	}
}

mlir::LogicalResult mlir::rlc::returnsVoid(mlir::FunctionType type)
{
	return mlir::success(
			type.getNumResults() == 0 or
			mlir::isa<mlir::rlc::VoidType>(type.getResult(0)));
}

static void typeToPretty(llvm::raw_ostream &OS, mlir::Type t)
{
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::TraitMetaType>(t))
	{
		OS << maybeType.getName() << "<";
		for (auto subtype : llvm::drop_end(maybeType.getTemplateParameters()))
		{
			typeToPretty(OS, subtype);
			OS << ", ";
		}
		typeToPretty(OS, maybeType.getTemplateParameters().back());
		OS << ">";
		return;
	}

	if (auto maybeType =
					mlir::dyn_cast<mlir::rlc::UncheckedTemplateParameterType>(t))
	{
		OS << maybeType.getName();
		if (maybeType.getTrait() != nullptr)
		{
			OS << ":" << maybeType.getTrait();
		}
		return;
	}
	if (auto pack = mlir::dyn_cast<TypePackType>(t))
	{
		llvm::interleaveComma(pack.getElements(), OS, [&](mlir::Type element) {
			typeToPretty(OS, element);
		});
		return;
	}
	if (auto expansion = mlir::dyn_cast<PackExpansionType>(t))
	{
		typeToPretty(OS, expansion.getPattern());
		OS << "...";
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(t))
	{
		OS << maybeType.getName();
		if (maybeType.getTrait() != nullptr)
		{
			OS << ":" << mlir::rlc::prettyTrait(maybeType.getTrait());
		}
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::IntegerType>(t))
	{
		if (maybeType.getSize() == 64)
			OS << "Int";
		else if (maybeType.getSize() == 8)
			OS << "Byte";
		else
			abort();
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::UnknownType>(t))
	{
		OS << "Unkown";
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::TypeCallType>(t))
	{
		OS << maybeType.getName() << "(";
		for (auto [index, argument] : llvm::enumerate(maybeType.getArguments()))
		{
			if (index != 0)
				OS << ", ";
			typeToPretty(OS, argument);
		}
		OS << ")";
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::PackExpansionType>(t))
	{
		typeToPretty(OS, maybeType.getPattern());
		OS << "...";
		return;
	}
	if (mlir::isa<mlir::rlc::TypeType>(t))
	{
		OS << "type";
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::AliasType>(t))
	{
		OS << maybeType.getName();
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::FloatType>(t))
	{
		OS << "Float";
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::BoolType>(t))
	{
		OS << "Bool";
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::VoidType>(t))
	{
		OS << "Void";
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::ClassType>(t))
	{
		OS << maybeType.getName();
		if (not maybeType.getExplicitTemplateParameters().empty())
		{
			OS << "<";
			for (auto t : llvm::drop_end(maybeType.getExplicitTemplateParameters()))
			{
				typeToPretty(OS, t);
				OS << ", ";
			}
			typeToPretty(OS, maybeType.getExplicitTemplateParameters().back());
			OS << ">";
		}
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::AlternativeType>(t))
	{
		if (not maybeType.getName().empty())
		{
			OS << maybeType.getName();
			return;
		}
		size_t i = 0;
		for (auto input : maybeType.getUnderlying())
		{
			i++;
			typeToPretty(OS, input);

			if (i != maybeType.getUnderlying().size())
				OS << " | ";
		}
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::ArrayType>(t))
	{
		typeToPretty(OS, maybeType.getUnderlying());
		OS << "[";
		typeToPretty(OS, maybeType.getSize());
		OS << "]";
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::StringLiteralType>(t))
	{
		OS << "StringLiteral";
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::ContextType>(t))
	{
		OS << "ctx ";
		typeToPretty(OS, maybeType.getUnderlying());
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::FrameType>(t))
	{
		OS << "frm ";
		typeToPretty(OS, maybeType.getUnderlying());
		return;
	}
	if (auto maybeType = mlir::dyn_cast<mlir::rlc::ReferenceType>(t))
	{
		OS << "ref ";
		typeToPretty(OS, maybeType.getUnderlying());
		return;
	}

	if (auto maybeType = mlir::dyn_cast<mlir::rlc::IntegerLiteralType>(t))
	{
		OS << maybeType.getValue();
		return;
	}

	if (auto maybeType = mlir::dyn_cast<mlir::rlc::ValueLiteralType>(t))
	{
		printValue(
				OS, maybeType.getValueType(), maybeType.getValue(), /*omitDefaults=*/true);
		return;
	}

	if (auto maybeType = mlir::dyn_cast<mlir::rlc::UncheckedValueLiteralType>(t))
	{
		printLiteral(OS, maybeType.getLiteral());
		return;
	}

	if (auto maybeType = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(t))
	{
		OS << maybeType.getName();
		if (maybeType.getTrait() != nullptr)
		{
			OS << ": ";
			typeToPretty(OS, maybeType.getTrait());
		}
		return;
	}

	if (auto maybeType = mlir::dyn_cast<mlir::rlc::ScalarUseType>(t))
	{
		if (maybeType.getUnderlying() != nullptr)
			typeToPretty(OS, maybeType.getUnderlying());
		else
			OS << maybeType.getReadType();
		if (maybeType.getExplicitTemplateParameters().size() != 0)
		{
			OS << "<";
			for (auto t : llvm::drop_end(maybeType.getExplicitTemplateParameters()))
			{
				typeToPretty(OS, t);
				OS << ", ";
			}
			typeToPretty(OS, maybeType.getExplicitTemplateParameters().back());
			OS << ">";
		}
		if (maybeType.getSize() != nullptr and
				maybeType.getSize() !=
						mlir::rlc::IntegerLiteralType::get(maybeType.getContext(), 0))
		{
			OS << "[";
			typeToPretty(OS, maybeType.getSize());
			OS << "]";
		}
		return;
	}

	if (auto maybeType = mlir::dyn_cast<mlir::rlc::OwningPtrType>(t))
	{
		OS << "OwningPtr<";
		typeToPretty(OS, maybeType.getUnderlying());
		OS << ">";
		return;
	}

	if (auto maybeType = mlir::dyn_cast<mlir::FunctionType>(t))
	{
		assert(maybeType.getResults().size() <= 1);

		OS << "(";
		for (size_t index = 0; index < maybeType.getNumInputs(); index++)
		{
			typeToPretty(OS, maybeType.getInput(index));
			if (index < maybeType.getNumInputs() - 1)
				OS << ", ";
		}
		OS << ")";
		OS << " -> ";
		if (not maybeType.getResults().empty())
		{
			typeToPretty(OS, maybeType.getResult(0));
		}
		else
		{
			OS << "Void";
		}
		return;
	}

	// what was written and could not be checked
	if (auto pattern = mlir::dyn_cast<mlir::rlc::TypePatternType>(t))
	{
		typeToPretty(OS, pattern.getPattern());
		return;
	}
	if (auto function = mlir::dyn_cast<mlir::rlc::FunctionUseType>(t))
	{
		OS << "(";
		llvm::interleave(
				function.getSubTypes(),
				OS,
				[&](mlir::Type type) { typeToPretty(OS, type); },
				" -> ");
		OS << ")";
		return;
	}

	OS << t;
}
namespace mlir::rlc
{
	static void typeToMangled(llvm::raw_ostream &OS, mlir::Type t)
	{
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::TraitMetaType>(t))
		{
			OS << maybeType.getName();
			// Deck<Int> and Deck<Bool> are different traits
			for (auto argument : maybeType.getTemplateParameters().drop_back())
			{
				OS << "_";
				typeToMangled(OS, argument);
			}
			return;
		}
		if (auto maybeType =
						mlir::dyn_cast<mlir::rlc::UncheckedTemplateParameterType>(t))
		{
			OS << "unchecked_" << maybeType.getName();
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::ContextType>(t))
		{
			typeToMangled(OS, maybeType.getUnderlying());
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::FrameType>(t))
		{
			typeToMangled(OS, maybeType.getUnderlying());
			return;
		}
		// aliases are only syntax sugar, they can still appear as template
		// arguments of a class and must mangle as the type they stand for
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::AliasType>(t))
		{
			typeToMangled(OS, maybeType.getUnderlying());
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(t))
		{
			OS << maybeType.getName();
			if (maybeType.getTrait() != nullptr)
			{
				OS << ":";
				typeToMangled(OS, maybeType.getTrait());
			}
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::StringLiteralType>(t))
		{
			OS << "strlit";
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::IntegerType>(t))
		{
			OS << "int" << int64_t(maybeType.getSize()) << "_t";
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::FloatType>(t))
		{
			OS << "double";
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::BoolType>(t))
		{
			OS << "bool";
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::VoidType>(t))
		{
			OS << "void";
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::ClassType>(t))
		{
			auto* dialect =
					t.getContext()->getLoadedDialect<mlir::rlc::RLCDialect>();
			if (auto name = dialect->valueTypeNames.find(t);
					name != dialect->valueTypeNames.end())
			{
				OS << name->second;
				return;
			}
			OS << maybeType.getName();
			if (not maybeType.getExplicitTemplateParameters().empty())
			{
				OS << "T";
				for (auto type : maybeType.getExplicitTemplateParameters())
				{
					typeToMangled(OS, type);
					OS << "T";
				}
			}
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::AlternativeType>(t))
		{
			if (not maybeType.getName().empty())
			{
				OS << maybeType.getName();
				return;
			}
			size_t i = 0;
			OS << "alt_";
			for (auto input : maybeType.getUnderlying())
			{
				i++;
				typeToMangled(OS, input);

				if (i != maybeType.getUnderlying().size())
					OS << "_or_";
			}
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::ArrayType>(t))
		{
			typeToMangled(OS, maybeType.getUnderlying());
			OS << "_";
			OS << maybeType.getArraySize();
			return;
		}
		if (auto maybeType = mlir::dyn_cast<mlir::rlc::ReferenceType>(t))
		{
			typeToMangled(OS, maybeType.getUnderlying());
			OS << "Ref";
			return;
		}

		if (auto maybeType = mlir::dyn_cast<mlir::rlc::OwningPtrType>(t))
		{
			typeToMangled(OS, maybeType.getUnderlying());
			OS << "Ptr";
			return;
		}

		if (auto maybeType = mlir::dyn_cast<mlir::FunctionType>(t))
		{
			assert(maybeType.getResults().size() <= 1);
			for (auto input : maybeType.getInputs())
			{
				OS << "_";
				typeToMangled(OS, input);
			}
			if (not maybeType.getResults().empty() and
					not mlir::isa<mlir::rlc::VoidType>(maybeType.getResults().front()))
			{
				OS << "_r_";
				typeToMangled(OS, maybeType.getResult(0));
			}
			return;
		}
		if (auto casted = mlir::dyn_cast<mlir::rlc::IntegerLiteralType>(t))
		{
			OS << casted.getValue();
			return;
		}
		if (auto casted = mlir::dyn_cast<mlir::rlc::ValueLiteralType>(t))
		{
			mangleValue(OS, casted.getValueType(), casted.getValue());
			return;
		}

		// types that exist only before templates are instantiated, as pack
		// expansions and type calls, are named only when the IR is printed:
		// their readable name, with what is not an identifier replaced
		for (char c : prettyType(t))
			OS << (llvm::isAlnum(c) ? c : '_');
	}
}	 // namespace mlir::rlc

std::string mlir::rlc::typeToMangled(mlir::Type t)
{
	std::string s;
	llvm::raw_string_ostream OS(s);

	typeToMangled(OS, t);
	OS.flush();

	return s;
}

std::string mlir::rlc::ClassType::mangledName() { return typeToMangled(*this); }

std::string mlir::rlc::AlternativeType::getMangledName()
{
	return typeToMangled(*this);
}

std::string mlir::rlc::mangledName(
		llvm::StringRef functionName,
		bool isMemberFunction,
		mlir::FunctionType type)
{
	std::string s;
	llvm::raw_string_ostream OS(s);
	assert(not isMemberFunction or type.getInputs().size() >= 1);

	OS << "rl_" << (isMemberFunction ? "m_" : "") << functionName << "_";
	typeToMangled(OS, type);
	OS.flush();

	return s;
}

std::string mlir::rlc::prettyPrintFunctionTypeWithNameArgs(
		mlir::FunctionType fType, mlir::rlc::FunctionInfoAttr attr)
{
	std::string toReturn = "(";
	size_t current = 0;
	if (fType.getNumInputs() != attr.getArguments().size())
		return mlir::rlc::prettyType(fType);

	for (auto [type, arg] : llvm::zip(fType.getInputs(), attr.getArguments()))
	{
		toReturn += mlir::rlc::prettyType(type);
		toReturn += " ";
		toReturn += arg.getName();
		current++;
		if (current != fType.getInputs().size())
			toReturn += ", ";
	}
	toReturn += ") ";
	if (fType.getNumResults() != 0 and
			not mlir::isa<mlir::rlc::VoidType>(fType.getResult(0)))
	{
		toReturn += " -> ";
		toReturn += mlir::rlc::prettyType(fType.getResult(0));
	}
	return toReturn;
}

std::string mlir::rlc::prettyType(mlir::Type type)
{
	std::string s;
	llvm::raw_string_ostream OS(s);

	typeToPretty(OS, type);
	OS.flush();

	return s;
}

std::string mlir::rlc::prettyTrait(mlir::rlc::TraitMetaType trait)
{
	std::string result = trait.getName().str();
	auto arguments = trait.getTemplateParameters().drop_back();
	if (arguments.empty())
		return result;
	result += "<";
	llvm::raw_string_ostream OS(result);
	llvm::interleaveComma(arguments, OS, [&](mlir::Type argument) {
		auto parameter = mlir::dyn_cast<TemplateParameterType>(argument);
		if (not parameter)
		{
			OS << prettyType(argument);
			return;
		}
		// those of the trait itself have a unique name
		auto name = parameter.getName();
		name.consume_front("TraitType");
		OS << name;
	});
	OS << ">";
	return result;
}

mlir::FunctionType mlir::rlc::replaceTemplateParameter(
		mlir::FunctionType original,
		mlir::rlc::TemplateParameterType toReplace,
		mlir::Type replacement)
{
	return mlir::cast<mlir::FunctionType>(original.replace(
			[toReplace, replacement](mlir::Type t) -> std::optional<mlir::Type> {
				if (auto Casted = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(t))
				{
					if (Casted == toReplace)
						return replacement;
				}

				return std::nullopt;
			})

	);
}

static mlir::Type resultTypeOrVoid(mlir::FunctionType fType)
{
	return fType.getNumResults() == 0
						 ? mlir::rlc::VoidType::get(fType.getContext())
						 : fType.getResults()[0];
}

static mlir::LogicalResult sameSignatureMethodExists(
		mlir::Location callPoint,
		ValueTable &table,
		llvm::StringRef functionName,
		mlir::FunctionType functionType)
{
	auto resolver = OverloadResolver::forTrait(table);
	auto inputs = functionType.getInputs();
	auto overloads = resolver.findOverloads(
			callPoint,
			resolver.isTraitFunctionMember(callPoint, functionName, inputs),
			functionName,
			inputs);

	for (auto &overload : overloads)
	{
		auto overloadType = mlir::cast<mlir::FunctionType>(overload.getType());
		auto expected = resultTypeOrVoid(functionType);

		if (resultTypeOrVoid(overloadType) == expected)
			return mlir::success();
		// what a template returns for these arguments, as Int for a Box<Int>
		// given to fun<T> draw(Box<T> box) -> T
		if (isTemplateType(resultTypeOrVoid(overloadType)).succeeded() and
				resultTypeOrVoid(
						resolver.match(callPoint, overload, inputs).signature) == expected)
			return mlir::success();
	}
	return mlir::failure();
}

mlir::LogicalResult
mlir::rlc::TraitMetaType::typeRespectsTraitFunctionDeclaration(
		mlir::Location callPoint,
		mlir::Type type,
		mlir::rlc::SymbolTable<mlir::Value> &table,
		size_t index)
{
	auto methodType =
			mlir::cast<mlir::FunctionType>(getRequestedFunctionTypes()[index]);
	auto instantiated = replaceTemplateParameter(
			methodType,
			mlir::cast<mlir::rlc::TemplateParameterType>(
					getTemplateParameters().back()),
			type);

	llvm::StringRef methodName = getRequestedFunctionNames()[index];
	return sameSignatureMethodExists(callPoint, table, methodName, instantiated);
}

mlir::LogicalResult mlir::rlc::TraitMetaType::typeRespectsTrait(
		mlir::Location callPoint,
		mlir::Type type,
		mlir::rlc::SymbolTable<mlir::Value> &table)
{
	// a pack respects a trait when each of its types does
	if (auto pack = mlir::dyn_cast<mlir::rlc::TypePackType>(type))
		return mlir::success(llvm::all_of(pack.getElements(), [&](mlir::Type element) {
			return typeRespectsTrait(callPoint, element, table).succeeded();
		}));
	for (size_t i : ::rlc::irange(getRequestedFunctionTypes().size()))
	{
		if (typeRespectsTraitFunctionDeclaration(callPoint, type, table, i)
						.failed())
			return mlir::failure();
	}
	return mlir::success();
}

bool mlir::rlc::isUnresolvedType(mlir::Type type)
{
	if (mlir::isa<
					mlir::rlc::ScalarUseType,
					mlir::rlc::FunctionUseType,
					mlir::rlc::UncheckedTemplateParameterType,
					mlir::rlc::UnknownType>(type))
		return true;
	if (auto casted = mlir::dyn_cast<mlir::FunctionType>(type))
		return llvm::any_of(casted.getInputs(), isUnresolvedType) or
					 llvm::any_of(casted.getResults(), isUnresolvedType);
	if (auto casted = mlir::dyn_cast<mlir::rlc::ReferenceType>(type))
		return isUnresolvedType(casted.getUnderlying());
	if (auto casted = mlir::dyn_cast<mlir::rlc::FrameType>(type))
		return isUnresolvedType(casted.getUnderlying());
	if (auto casted = mlir::dyn_cast<mlir::rlc::ContextType>(type))
		return isUnresolvedType(casted.getUnderlying());
	if (auto casted = mlir::dyn_cast<mlir::rlc::OwningPtrType>(type))
		return isUnresolvedType(casted.getUnderlying());
	if (auto casted = mlir::dyn_cast<mlir::rlc::ArrayType>(type))
		return isUnresolvedType(casted.getUnderlying()) or
					 isUnresolvedType(casted.getSize());
	if (auto casted = mlir::dyn_cast<mlir::rlc::AlternativeType>(type))
		return llvm::any_of(casted.getUnderlying(), isUnresolvedType);
	if (auto casted = mlir::dyn_cast<mlir::rlc::TypeCallType>(type))
		return llvm::any_of(casted.getArguments(), isUnresolvedType);
	return false;
}

mlir::LogicalResult mlir::rlc::isTemplateType(mlir::Type type)
{
	mlir::DenseMap<mlir::Type, bool> table;
	return isTemplateType(type, table);
}

mlir::LogicalResult mlir::rlc::isTemplateType(
		mlir::Type type, mlir::DenseMap<mlir::Type, bool> &table)
{
	if (auto t = table.find(type); t != table.end())
		return mlir::success(t->getSecond());

	if (auto pack = mlir::dyn_cast<TypePackType>(type))
		return mlir::success(llvm::any_of(pack.getElements(), [&](mlir::Type item) {
			return isTemplateType(item, table).succeeded();
		}));
	if (auto expansion = mlir::dyn_cast<PackExpansionType>(type))
		return isTemplateType(expansion.getPattern(), table);
	if (auto pattern = mlir::dyn_cast<TypePatternType>(type))
		return isTemplateType(pattern.getPattern(), table);
	if (auto alias = mlir::dyn_cast<AliasType>(type))
		return isTemplateType(alias.getUnderlying(), table);
	if (auto casted = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(type))
	{
		table[type] = true;
		return mlir::success();
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::ClassType>(type))
	{
		for (auto child : casted.getExplicitTemplateParameters())
			if (isTemplateType(child, table).succeeded())
			{
				table[type] = true;
				return mlir::success();
			}
		if (not casted.isInitialized())
		{
			table[type] = false;
			return mlir::failure();
		}

		for (auto child : casted.getMembers())
			if (isTemplateType(child.getType(), table).succeeded())
			{
				table[type] = true;
				return mlir::success();
			}
		table[type] = false;
		return mlir::failure();
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::AlternativeType>(type))
	{
		for (auto child : casted.getUnderlying())
			if (isTemplateType(child, table).succeeded())
			{
				table[type] = true;
				return mlir::success();
			}

		table[type] = false;
		return mlir::failure();
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::TypeCallType>(type))
	{
		if (casted.getResult() != nullptr)
		{
			auto success = isTemplateType(casted.getResult(), table);
			table[type] = success.succeeded();
			return success;
		}
		for (auto child : casted.getArguments())
			if (isTemplateType(child, table).succeeded())
			{
				table[type] = true;
				return mlir::success();
			}

		table[type] = false;
		return mlir::failure();
	}

	if (auto casted = mlir::dyn_cast<mlir::FunctionType>(type))
	{
		for (auto child : casted.getInputs())
			if (isTemplateType(child, table).succeeded())
			{
				table[type] = true;
				return mlir::success();
			}

		for (auto child : casted.getResults())
			if (isTemplateType(child, table).succeeded())
			{
				table[type] = true;
				return mlir::success();
			}

		table[type] = false;
		return mlir::failure();
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::FrameType>(type))
	{
		auto success = isTemplateType(casted.getUnderlying(), table);
		table[type] = success.succeeded();
		return success;
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::ContextType>(type))
	{
		auto success = isTemplateType(casted.getUnderlying(), table);
		table[type] = success.succeeded();
		return success;
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::StringLiteralType>(type))
	{
		table[type] = false;
		return mlir::failure();
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::ReferenceType>(type))
	{
		auto success = isTemplateType(casted.getUnderlying(), table);
		table[type] = success.succeeded();
		return success;
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::ArrayType>(type))
	{
		auto isTemplate =
				(isTemplateType(casted.getUnderlying(), table).succeeded() or
				 isTemplateType(casted.getSize(), table).succeeded());

		table[type] = isTemplate;
		return mlir::success(isTemplate);
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::IntegerType>(type))
	{
		table[type] = false;
		return mlir::failure();
	}
	if (auto casted = mlir::dyn_cast<mlir::rlc::FloatType>(type))
	{
		table[type] = false;
		return mlir::failure();
	}
	if (auto casted = mlir::dyn_cast<mlir::rlc::BoolType>(type))
	{
		table[type] = false;
		return mlir::failure();
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::VoidType>(type))
	{
		table[type] = false;
		return mlir::failure();
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::TraitMetaType>(type))
	{
		table[type] = false;
		return mlir::failure();
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::OwningPtrType>(type))
	{
		auto success = isTemplateType(casted.getUnderlying(), table);
		table[type] = success.succeeded();
		return success;
	}

	if (mlir::isa<
					mlir::rlc::IntegerLiteralType,
					mlir::rlc::ValueLiteralType,
					mlir::rlc::UncheckedValueLiteralType>(type))
	{
		table[type] = false;
		return mlir::failure();
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::ScalarUseType>(type))
	{
		table[type] = false;
		return mlir::failure();
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::FunctionUseType>(type))
	{
		table[type] = false;
		return mlir::failure();
	}

	// the type of fields holding types, such as type t in a compile time class
	if (mlir::isa<mlir::rlc::TypeType>(type))
	{
		table[type] = false;
		return mlir::failure();
	}

	type.dump();
	llvm_unreachable("unhandled type");
	return mlir::failure();
}

mlir::Type mlir::rlc::decayCtxFrmType(mlir::Type t)
{
	if (auto casted = mlir::dyn_cast<mlir::rlc::FrameType>(t))
		return casted.getUnderlying();
	if (auto casted = mlir::dyn_cast<mlir::rlc::ContextType>(t))
		return casted.getUnderlying();
	return t;
}

int64_t mlir::rlc::ArrayType::getArraySize()
{
	return mlir::cast<mlir::rlc::IntegerLiteralType>(getSize()).getValue();
}

void mlir::rlc::TraitMetaType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	if (not ctx.insideTemplate())
		OS << getName();
	llvm::SmallVector<mlir::Type, 2> nonTemplateTYpes;
	for (auto type : llvm::drop_end(getTemplateParameters()))
	{
		// the parameters of the trait itself, where no arguments are written
		if (auto parameter = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(type);
				parameter and parameter.getName().starts_with("TraitType"))
			continue;
		nonTemplateTYpes.push_back(type);
	}

	if (nonTemplateTYpes.empty())
		return;
	OS << "<";
	for (auto parameter : llvm::drop_end(nonTemplateTYpes))
	{
		mlir::cast<mlir::rlc::RLCSerializable>(parameter).rlc_serialize(OS, ctx);
		OS << ", ";
	}
	mlir::cast<mlir::rlc::RLCSerializable>(nonTemplateTYpes.back())
			.rlc_serialize(OS, ctx);
	OS << ">";
}

void mlir::rlc::IntegerType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	if (getSize() == 64)
		OS << "Int";
	else if (getSize() == 8)
		OS << "Byte";
	else
	{
		dump();
		abort();
	}
}

void mlir::rlc::AliasType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	OS << getName();
	if (getExplicitTemplateParameters().empty())
		return;
	OS << "<";
	for (auto templateParameter : llvm::drop_end(getExplicitTemplateParameters()))
	{
		mlir::cast<mlir::rlc::RLCSerializable>(templateParameter)
				.rlc_serialize(OS, ctx);
		OS << ", ";
	}
	mlir::cast<mlir::rlc::RLCSerializable>(getExplicitTemplateParameters().back())
			.rlc_serialize(OS, ctx);
	OS << ">";
}

void mlir::rlc::StringLiteralType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	OS << "StringLiteral";
}

void mlir::rlc::FloatType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	OS << "Float";
}

void mlir::rlc::TypeType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	OS << "type";
}

void mlir::rlc::BoolType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	OS << "Bool";
}

void mlir::rlc::ReferenceType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	OS << "ref ";
	mlir::cast<mlir::rlc::RLCSerializable>(getUnderlying())
			.rlc_serialize(OS, ctx);
}

void mlir::rlc::OwningPtrType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	OS << "OwningPtr<";
	mlir::cast<mlir::rlc::RLCSerializable>(getUnderlying())
			.rlc_serialize(OS, ctx);
	OS << ">";
}

void mlir::rlc::AlternativeType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	if (not getName().empty())
	{
		OS << getName();
		return;
	}

	for (size_t i = 0; i != getUnderlying().size(); i++)
	{
		mlir::cast<mlir::rlc::RLCSerializable>(getUnderlying()[i])
				.rlc_serialize(OS, ctx);
		if (i + 1 != getUnderlying().size())
			OS << " | ";
	}
}

static void serializeLongForm(
		mlir::rlc::ClassType type,
		llvm::raw_ostream &OS,
		const mlir::rlc::SerializationContext &ctx);

void mlir::rlc::ArrayType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	// in Board.one[3] the brackets would be a step of the path
	if (auto path = mlir::dyn_cast<mlir::rlc::ClassType>(getUnderlying());
			path and path.getName() == "Path")
		serializeLongForm(path, OS, ctx);
	else
		mlir::cast<mlir::rlc::RLCSerializable>(getUnderlying())
				.rlc_serialize(OS, ctx);
	OS << "[";
	mlir::cast<mlir::rlc::RLCSerializable>(getSize()).rlc_serialize(OS, ctx);
	OS << "]";
}

bool mlir::rlc::TemplateParameterType::isIntParameter() const
{
	auto integer = mlir::dyn_cast_or_null<mlir::rlc::IntegerType>(getValueType());
	return integer and integer.getSize() == 64;
}

void mlir::rlc::TemplateParameterType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	// the trait is written only where the parameter is declared
	if (getName().starts_with("TraitType"))
		OS << getName().drop_front(9);
	else
		OS << getName();
}

mlir::Type mlir::rlc::AliasType::rename(llvm::StringRef newName) const
{
	return mlir::rlc::AliasType::get(newName, getUnderlying());
}

mlir::Type mlir::rlc::ClassType::rename(llvm::StringRef newName) const
{
	return getNewIdentified(
			getContext(), newName, getMembers(), getExplicitTemplateParameters());
}

void mlir::rlc::ContextType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	OS << "ctx ";
	mlir::cast<mlir::rlc::RLCSerializable>(getUnderlying())
			.rlc_serialize(OS, ctx);
}

void mlir::rlc::FrameType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	OS << "frm ";
	mlir::cast<mlir::rlc::RLCSerializable>(getUnderlying())
			.rlc_serialize(OS, ctx);
}

void mlir::rlc::ValueLiteralType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	printValue(OS, getValueType(), getValue(), /*omitDefaults=*/true);
}

void mlir::rlc::UncheckedValueLiteralType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	printLiteral(OS, getLiteral());
}

void mlir::rlc::IntegerLiteralType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	OS << getValue();
}

// Name<A, B>
static void serializeLongForm(
		mlir::rlc::ClassType type,
		llvm::raw_ostream &OS,
		const mlir::rlc::SerializationContext &ctx)
{
	OS << type.getName();
	if (type.getExplicitTemplateParameters().size() != 0)
	{
		auto ctx2 = ctx;
		auto _ = ctx2.startTemplate();
		OS << "<";
		for (auto templateParameter :
				 llvm::drop_end(type.getExplicitTemplateParameters()))
		{
			mlir::cast<mlir::rlc::RLCSerializable>(templateParameter)
					.rlc_serialize(OS, ctx2);
			OS << ", ";
		}

		mlir::cast<mlir::rlc::RLCSerializable>(
				type.getExplicitTemplateParameters().back())
				.rlc_serialize(OS, ctx2);
		if (mlir::rlc::isPackParameter(type.getExplicitTemplateParameters().back()))
			OS << "...";
		OS << ">";
	}
	else if (ctx.isPackClass(type.getName()))
		OS << "<>";
}

// the name of the field a step of a path visits, or null for an index. The
// formatter keeps literals as they were written, so they may be unchecked.
static mlir::StringAttr pathFieldName(mlir::Type step)
{
	if (auto literal = mlir::dyn_cast<mlir::rlc::ValueLiteralType>(step))
		return mlir::dyn_cast<mlir::StringAttr>(literal.getValue());
	if (auto literal = mlir::dyn_cast<mlir::rlc::UncheckedValueLiteralType>(step))
		return mlir::dyn_cast<mlir::StringAttr>(literal.getLiteral());
	return nullptr;
}

// Writes Path<Board, "slots", I> as Board.slots[I]. Returns false, without
// writing anything, when the parser would not read the short form back: it
// needs a field right after the root, and only a plain name between brackets.
static bool serializePathShorthand(
		mlir::rlc::ClassType type,
		llvm::raw_ostream &OS,
		const mlir::rlc::SerializationContext &ctx)
{
	using namespace mlir::rlc;
	auto args = type.getExplicitTemplateParameters();
	if (type.getName() != "Path" or args.size() < 2 or not pathFieldName(args[1]))
		return false;

	// a root that is itself a path would merge with the steps
	auto rootClass = mlir::dyn_cast<ClassType>(args.front());
	if (not mlir::isa<ClassType, AliasType, TypeCallType>(args.front()) or
			(rootClass and rootClass.getName() == "Path"))
		return false;

	// parameters are written without their trait, as inside of < >
	auto stepCtx = ctx;
	auto _ = stepCtx.startTemplate();
	std::string text;
	llvm::raw_string_ostream stream(text);
	mlir::cast<RLCSerializable>(args.front()).rlc_serialize(stream, stepCtx);
	for (auto step : args.drop_front())
	{
		if (auto field = pathFieldName(step))
		{
			stream << "." << field.getValue();
			continue;
		}
		auto serializable = mlir::dyn_cast<RLCSerializable>(step);
		if (not serializable or mlir::isa<TypeType>(step))
			return false;
		std::string index;
		llvm::raw_string_ostream indexStream(index);
		serializable.rlc_serialize(indexStream, stepCtx);
		if (index.empty() or llvm::isDigit(index.front()) or
				not llvm::all_of(
						index, [](char c) { return llvm::isAlnum(c) or c == '_'; }))
			return false;
		stream << "[" << index << "]";
	}
	OS << text;
	return true;
}

void mlir::rlc::ClassType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	if (serializePathShorthand(*this, OS, ctx))
		return;
	serializeLongForm(*this, OS, ctx);
}

void mlir::rlc::PackExpansionType::rlc_serialize(
		llvm::raw_ostream &OS, const SerializationContext &ctx) const
{
	mlir::cast<RLCSerializable>(getPattern()).rlc_serialize(OS, ctx);
	OS << "...";
}

void mlir::rlc::TypeCallType::rlc_serialize(
		llvm::raw_ostream &OS, const mlir::rlc::SerializationContext &ctx) const
{
	OS << getName() << "(";
	for (auto [index, argument] : llvm::enumerate(getArguments()))
	{
		if (index != 0)
			OS << ", ";
		mlir::cast<mlir::rlc::RLCSerializable>(argument).rlc_serialize(OS, ctx);
	}
	OS << ")";
}

namespace
{

	bool isOpening(char c) { return c == '<' or c == '[' or c == '{' or c == '('; }
	bool isClosing(char c) { return c == '>' or c == ']' or c == '}' or c == ')'; }

	// calls visit with each character of text outside of string literals and
	// of the arrows of function types, with its index and the nesting depth of
	// brackets before it; visit returns false to stop
	template<typename Visit>
	void scanType(llvm::StringRef text, Visit visit)
	{
		int depth = 0;
		for (size_t i = 0; i < text.size(); i++)
		{
			char c = text[i];
			if (c == '"')
			{
				for (i++; i < text.size() and text[i] != '"'; i++)
					if (text[i] == '\\')
						i++;
				continue;
			}
			if (c == '-' and i + 1 < text.size() and text[i + 1] == '>')
			{
				i++;
				continue;
			}
			if (not visit(i, depth))
				return;
			if (isOpening(c))
				depth++;
			else if (isClosing(c))
				depth--;
		}
	}

	// A type written on one line, broken over several when it does not fit in
	// maxLineWidth starting at column: the arguments of its first bracket go
	// one per line, indented by four more than indent, and the bracket closes
	// on a line of its own. A bracket with a single argument opens and closes
	// together with it, as in Cell<[ ... ]>.
	std::string breakLongTypeImpl(llvm::StringRef text, unsigned column, unsigned indent, unsigned maxLineWidth)
	{
		if (column + text.size() <= maxLineWidth)
			return text.str();

		std::optional<size_t> open;
		std::optional<size_t> close;
		llvm::SmallVector<size_t, 4> commas;
		scanType(text, [&](size_t i, int depth) {
			char c = text[i];
			if (not open)
			{
				if (depth == 0 and isOpening(c))
					open = i;
				return true;
			}
			if (depth == 1 and isClosing(c))
			{
				close = i;
				return false;
			}
			if (depth == 1 and c == ',')
				commas.push_back(i);
			return true;
		});
		if (not open or not close or *close == *open + 1)
			return text.str();

		auto prefix = text.take_front(*open + 1);
		auto suffix = text.drop_front(*close);
		llvm::SmallVector<llvm::StringRef, 4> elements;
		size_t start = *open + 1;
		for (size_t comma : commas)
		{
			elements.push_back(text.slice(start, comma).trim());
			start = comma + 1;
		}
		elements.push_back(text.slice(start, *close).trim());

		if (elements.size() == 1)
			return prefix.str() +
						 breakLongTypeImpl(elements.front(), column + prefix.size(), indent, maxLineWidth) +
						 suffix.str();

		std::string out = prefix.str() + "\n";
		unsigned inner = indent + 4;
		for (auto [index, element] : llvm::enumerate(elements))
		{
			out += std::string(inner, ' ');
			out += breakLongTypeImpl(element, inner, inner, maxLineWidth);
			if (index + 1 != elements.size())
				out += ",";
			out += "\n";
		}
		out += std::string(indent, ' ');
		out += suffix.str();
		return out;
	}

}	 // namespace

std::string mlir::rlc::breakLongType(
		llvm::StringRef text, unsigned column, unsigned indent, unsigned width)
{
	return breakLongTypeImpl(text, column, indent, width);
}
