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
#include "ReservedNames.hpp"
#include "rlc/conversions/RLCToC.hpp"

#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/TypeSwitch.h"
#include "llvm/Support/Format.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/TrivialCopy.hpp"
#include "rlc/dialect/Types.hpp"
#include "rlc/dialect/Visits.hpp"

using namespace rlc;

static std::string nonArrayTypeToString(
		mlir::Type type, bool unionClassQualified = true)
{
	std::string O;
	llvm::raw_string_ostream OS(O);
	llvm::TypeSwitch<mlir::Type>(type)
			.Case([&](mlir::rlc::ClassType Class) {
				OS << (unionClassQualified ? "union " : "")
					 << mlir::rlc::cName(Class.mangledName());
			})
			.Case([&](mlir::rlc::AlternativeType alternative) {
				OS << (unionClassQualified ? "struct " : "")
					 << mlir::rlc::cName(alternative.getMangledName());
			})
			.Case<mlir::rlc::FloatType>([&](mlir::rlc::FloatType) { OS << "double"; })
			.Case<mlir::rlc::StringLiteralType>(
					[&](mlir::rlc::StringLiteralType) { OS << "char*"; })
			.Case<mlir::rlc::BoolType>([&](mlir::rlc::BoolType) { OS << "bool"; })
			.Case<mlir::rlc::IntegerType>([&](mlir::rlc::IntegerType Type) {
				OS << "int" << Type.getSize() << "_t";
			})
			.Case<mlir::rlc::VoidType>([&](mlir::rlc::VoidType) { OS << "void"; })
			.Case<mlir::rlc::IntegerLiteralType>(
					[&](mlir::rlc::IntegerLiteralType t) { OS << t.getValue(); })
			.Case<mlir::rlc::ValueLiteralType>([&](mlir::rlc::ValueLiteralType t) {
				OS << mlir::rlc::typeToMangled(t);
			})
			.Default([](auto type) {
				type.dump();
				llvm_unreachable(
						"while emitting c header, recieved  a unexpected type");
			});
	OS.flush();
	return O;
}

static mlir::Type withoutFrame(mlir::Type type)
{
	if (auto casted = mlir::dyn_cast<mlir::rlc::FrameType>(type))
		return casted.getUnderlying();
	if (auto casted = mlir::dyn_cast<mlir::rlc::ContextType>(type))
		return casted.getUnderlying();
	return type;
}

// returns the innermost element type and the C dimensions of an array, from
// the outermost one. Int[2][3] is three arrays of two integers, that is
// int64_t name[3][2] in C.
static std::pair<mlir::Type, std::string> splitArray(mlir::rlc::ArrayType array)
{
	std::string dimensions;
	mlir::Type type = array;
	while (auto casted = mlir::dyn_cast<mlir::rlc::ArrayType>(type))
	{
		dimensions += "[" +
									std::to_string(mlir::cast<mlir::rlc::IntegerLiteralType>(
																		 casted.getSize())
																		 .getValue()) +
									"]";
		type = withoutFrame(casted.getUnderlying());
	}
	return { type, dimensions };
}

// the name of a parameter that points to a value of the given type. A
// pointer to an array needs parentheses: int64_t (*name)[3].
static std::string pointerName(llvm::StringRef name, mlir::Type type)
{
	if (mlir::isa<mlir::rlc::ArrayType>(withoutFrame(type)))
		return ("(* " + name + ")").str();
	return ("* " + name).str();
}

static std::string typeToString(
		mlir::Type type, bool unionClassQualified = true)
{
	if (auto casted = mlir::dyn_cast<mlir::rlc::FrameType>(type))
		type = casted.getUnderlying();
	else if (auto casted = mlir::dyn_cast<mlir::rlc::ContextType>(type))
		type = casted.getUnderlying();

	std::string O;
	llvm::raw_string_ostream OS(O);
	llvm::TypeSwitch<mlir::Type>(type)
			.Case<mlir::rlc::ArrayType>([&](mlir::rlc::ArrayType array) {
				auto [element, dimensions] = splitArray(array);
				OS << typeToString(element, unionClassQualified) << dimensions;
			})
			.Case<mlir::rlc::OwningPtrType>([&](mlir::rlc::OwningPtrType ptr) {
				OS << typeToString(ptr.getUnderlying(), unionClassQualified);
				OS << "*";
			})
			.Case<mlir::rlc::ReferenceType>([&](mlir::rlc::ReferenceType ptr) {
				OS << typeToString(ptr.getUnderlying());
				OS << "*";
			})
			.Default([&](auto type) {
				OS << nonArrayTypeToString(type, unionClassQualified);
			});
	OS.flush();
	return O;
}

static void printTypeField(
		llvm::StringRef fieldName,
		mlir::Type type,
		llvm::raw_ostream& OS,
		bool isRef = false)
{
	if (auto casted = mlir::dyn_cast<mlir::rlc::FrameType>(type))
		type = casted.getUnderlying();
	else if (auto casted = mlir::dyn_cast<mlir::rlc::ContextType>(type))
		type = casted.getUnderlying();

	llvm::TypeSwitch<mlir::Type>(type)
			.Case<mlir::rlc::ArrayType>([&](mlir::rlc::ArrayType array) {
				auto [element, dimensions] = splitArray(array);
				printTypeField(fieldName, element, OS, isRef);
				OS << dimensions;
			})
			.Case<mlir::rlc::OwningPtrType>([&](mlir::rlc::OwningPtrType ptr) {
				OS << typeToString(ptr.getUnderlying());
				OS << "*";
			})
			.Case<mlir::rlc::ReferenceType>([&](mlir::rlc::ReferenceType ptr) {
				OS << typeToString(ptr.getUnderlying());
				OS << "*";
			})
			.Default([&](auto type) { OS << nonArrayTypeToString(type); });

	if (not mlir::isa<mlir::rlc::ArrayType>(type))
	{
		if (isRef)
			OS << "(&";
		OS << " " << fieldName;
		if (isRef)
			OS << ")";
	}
}

static bool isFunctionSelfAssign(
		llvm::StringRef name, mlir::FunctionType type, mlir::Type self)
{
	return name == "assign" and type.getNumInputs() == 2 and
				 type.getInputs()[0] == self and type.getInputs()[1] == self;
}

static void printMethodOfType(
		llvm::raw_ostream& OS,
		mlir::Type self,
		mlir::FunctionType type,
		llvm::StringRef name,
		llvm::StringRef mangledName,
		llvm::ArrayRef<llvm::StringRef> originalNames,
		mlir::rlc::ModuleBuilder& builder,
		bool isDecl)
{
	mlir::rlc::ParameterNames argNames(originalNames, mlir::rlc::cName);
	std::string selfName = mlir::rlc::cName(mlir::rlc::typeToMangled(self));
	bool isSelfAssign = isFunctionSelfAssign(name, type, self);
	bool returnsVoid = type.getResults().empty() or
										 mlir::isa<mlir::rlc::VoidType>(type.getResults()[0]);
	if (not isDecl)
		OS << "inline ";

	bool needReturnType = name != "drop" and name != "init";

	if (not needReturnType)
	{
		// nothing to print
	}
	else if (isSelfAssign)
		OS << selfName << "& ";
	else if (returnsVoid)
		OS << "void ";
	else
		OS << typeToString(type.getResults()[0]) << " ";

	if (not isDecl)
		OS << selfName << "::";

	if (name == "drop")
	{
		OS << "~" << selfName << "(";
	}
	else if (name == "init")
	{
		OS << selfName << "(";
	}
	else if (name == "assign")
	{
		OS << "operator=(";
	}
	else if (name == "equal")
	{
		OS << "operator==(";
	}
	else
	{
		OS << mlir::rlc::cName(name) << "(";
	}

	for (size_t i = 1; i < argNames.size(); i++)
	{
		printTypeField(argNames[i], type.getInput(i), OS, true);
		if (i + 1 != argNames.size())
			OS << ", ";
	}
	OS << ")";
	if (isDecl)
	{
		OS << ";\n";
		return;
	}
	OS << " {\n";
	if (not returnsVoid)
	{
		bool needsToInvokeDestructor =
				mlir::isa<mlir::rlc::ClassType>(type.getResult(0)) or
				mlir::isa<mlir::rlc::AlternativeType>(type.getResult(0));
		OS.indent(1);
		OS << "union ToReturn { " << typeToString(type.getResult(0))
			 << " payload; ToReturn() {}; ~ToReturn() {";
		if (needsToInvokeDestructor)
			OS << " payload.~" << typeToString(type.getResult(0), false) << "();";
		OS << " } }	_rl__result;\n";
	}
	OS.indent(1);
	OS << mangledName << "(";
	if (not returnsVoid)
	{
		OS << "&_rl__result.payload, ";
	}
	OS << "this";
	for (size_t i = 1; i < argNames.size(); i++)
		OS << ", &" << argNames[i];

	OS << ");\n";
	if (not returnsVoid)
	{
		OS.indent(1);
		OS << "return _rl__result.payload;\n";
	}

	if (isSelfAssign)
	{
		OS << "return *this;\n";
	}

	OS << "}\n";
}

static void printMethodsOfType(
		mlir::Type type,
		llvm::raw_ostream& OS,
		llvm::SetVector<mlir::Value>& methods,
		mlir::rlc::ModuleBuilder& builder,
		bool isDecl)
{
	if (methods.empty())
		return;
	for (auto method : methods)
	{
		if (auto f = method.getDefiningOp<mlir::rlc::FunctionOp>())
		{
			if (f.isDeclaration())
				continue;
			printMethodOfType(
					OS,
					type,
					f.getFunctionType(),
					f.getUnmangledName(),
					f.getMangledName(),
					f.getArgNames(),
					builder,
					isDecl);
		}
		if (auto f = method.getDefiningOp<mlir::rlc::ActionFunction>())
		{
			printMethodOfType(
					OS,
					type,
					f.getIsDoneFunctionType(),
					"is_done",
					mlir::rlc::mangledName("is_done", true, f.getIsDoneFunctionType()),
					{ "self" },
					builder,
					isDecl);

			for (auto value : f.getActions())
			{
				auto action = mlir::cast<mlir::rlc::ActionStatement>(
						builder.actionFunctionValueToActionStatement(value).front());

				llvm::SmallVector<llvm::StringRef, 2> attrs({ "self" });
				for (auto attr : action.getDeclaredNames())
					attrs.push_back(attr);
				printMethodOfType(
						OS,
						type,
						mlir::cast<mlir::FunctionType>(value.getType()),
						action.getName(),
						mlir::rlc::mangledName(
								action.getName(),
								true,
								mlir::cast<mlir::FunctionType>(value.getType())),
						attrs,
						builder,
						isDecl);

				auto can_type = mlir::FunctionType::get(
						value.getContext(),
						mlir::cast<mlir::FunctionType>(value.getType()).getInputs(),
						{ mlir::rlc::BoolType::get(value.getContext()) });
				printMethodOfType(
						OS,
						type,
						can_type,
						"can_" + action.getName().str(),
						mlir::rlc::mangledName(
								"can_" + action.getName().str(), true, can_type),
						attrs,
						builder,
						isDecl);
			}
		}
	}
}

static void printCPPOverloadPrecondition(
		llvm::raw_ostream& OS,
		mlir::FunctionType type,
		llvm::StringRef name,
		llvm::StringRef mangledName,
		llvm::ArrayRef<llvm::StringRef> originalNames,
		mlir::rlc::ModuleBuilder& builder)
{
	// do not emit a proper wrapper for arrays, it is not clear how to do that
	for (auto t : type.getInputs())
		if (mlir::isa<mlir::rlc::ArrayType>(t))
			return;

	if (name == "main")
		return;

	mlir::rlc::ParameterNames argNames(originalNames, mlir::rlc::cName);
	OS << "inline ";

	OS << "bool can_" << name << "(";

	for (size_t i = 0; i < argNames.size(); i++)
	{
		printTypeField(argNames[i], type.getInput(i), OS, true);
		if (i + 1 != argNames.size())
			OS << ", ";
	}
	OS << ")";
	OS << " {\nbool toReturn;\n";
	OS.indent(1);
	OS << mangledName << "(";
	OS << "&toReturn ";
	if (0 != argNames.size())
		OS << ", ";
	for (size_t i = 0; i < argNames.size(); i++)
	{
		OS << "&" << argNames[i];
		if (i + 1 != argNames.size())
			OS << ", ";
	}

	OS << ");\n";
	OS.indent(1);
	OS << "return toReturn;\n";

	OS << "}\n";
}

static void printCPPOverload(
		llvm::raw_ostream& OS,
		mlir::FunctionType type,
		llvm::StringRef name,
		llvm::StringRef mangledName,
		llvm::ArrayRef<llvm::StringRef> originalNames,
		mlir::rlc::ModuleBuilder& builder)
{
	// do not emit a proper wrapper for arrays, it is not clear how to do that
	for (auto t : type.getInputs())
		if (mlir::isa<mlir::rlc::ArrayType>(t))
			return;

	if (name == "main")
		return;

	bool returnsVoid = type.getResults().empty() or
										 mlir::isa<mlir::rlc::VoidType>(type.getResults()[0]);
	mlir::rlc::ParameterNames argNames(originalNames, mlir::rlc::cName);
	OS << "inline ";

	if (returnsVoid)
		OS << "void ";
	else
		OS << typeToString(type.getResults()[0]) << " ";

	OS << mlir::rlc::cName(name) << "(";

	for (size_t i = 0; i < argNames.size(); i++)
	{
		printTypeField(argNames[i], type.getInput(i), OS, true);
		if (i + 1 != argNames.size())
			OS << ", ";
	}
	OS << ")";
	OS << " {\n";
	if (not returnsVoid)
	{
		bool needsToInvokeDestructor =
				mlir::isa<mlir::rlc::ClassType>(type.getResult(0)) or
				mlir::isa<mlir::rlc::AlternativeType>(type.getResult(0));
		OS.indent(1);
		OS << "union ToReturn { " << typeToString(type.getResult(0))
			 << " payload; ToReturn() {}; ~ToReturn() {";
		if (needsToInvokeDestructor)
			OS << " payload.~" << typeToString(type.getResult(0), false) << "();";
		OS << " } }	_rl__result;\n";
	}
	OS.indent(1);
	OS << mangledName << "(";
	if (not returnsVoid)
	{
		OS << "&_rl__result.payload ";
		if (0 != argNames.size())
			OS << ", ";
	}
	for (size_t i = 0; i < argNames.size(); i++)
	{
		OS << "&" << argNames[i];
		if (i + 1 != argNames.size())
			OS << ", ";
	}

	OS << ");\n";
	if (not returnsVoid)
	{
		OS.indent(1);
		OS << "return _rl__result.payload;\n";
	}

	OS << "}\n";
}

static void printTypeDecl(mlir::Type type, llvm::raw_ostream& OS)
{
	llvm::TypeSwitch<mlir::Type>(type)
			.Case([&](mlir::rlc::AlternativeType alternative) {
				OS << "struct " << mlir::rlc::cName(alternative.getMangledName())
					 << ";\n";
			})
			.Case([&](mlir::rlc::ClassType Class) {
				auto name = mlir::rlc::cName(Class.mangledName());
				OS << "typedef union " << name << " " << name << ";\n";
			})
			.Case<
					mlir::rlc::IntegerType,
					mlir::rlc::BoolType,
					mlir::rlc::FloatType,
					mlir::rlc::StringLiteralType,
					mlir::rlc::OwningPtrType,
					mlir::rlc::ReferenceType,
					mlir::rlc::IntegerLiteralType,
					mlir::rlc::ValueLiteralType,
					mlir::rlc::ArrayType,
					mlir::rlc::VoidType,
					mlir::FunctionType>([&](auto) {	 // Pass, already defined by C
			})
			.Default([](auto type) {
				type.dump();
				llvm_unreachable(
						"while emitting c header, recieved  a unexpected type");
			});
}

static void printSpecialFunctions(
		llvm::StringRef typeName,
		llvm::raw_ostream& OS,
		llvm::SetVector<mlir::Value>& methods)
{
	if (llvm::count_if(methods, [&](mlir::Value value) -> bool {
				auto casted = value.getDefiningOp<mlir::rlc::FunctionOp>();
				if (casted == nullptr)
					return false;
				if (casted.getFunctionType().getNumInputs() == 0)
					return false;
				return isFunctionSelfAssign(
						casted.getUnmangledName(),
						casted.getFunctionType(),
						casted.getFunctionType().getInput(0));
			}) == 0)
	{
		OS << typeName << "& operator=(const " << typeName
			 << "& other) = delete;\n";
	}
	else
		OS << typeName << "(const " << typeName << "& other) : " << typeName
			 << "() {*this = const_cast<" << typeName << "&>(other);}\n";

	OS << typeName << "(" << typeName << "&& other) = delete;\n";
	OS << typeName << "& operator=(" << typeName << "&& other) = delete;\n";

	if (llvm::count_if(methods, [&](mlir::Value value) -> bool {
				auto casted = value.getDefiningOp<mlir::rlc::FunctionOp>();
				if (casted == nullptr)
					return false;
				return casted.getUnmangledName() == "init";
			}) == 0)
	{
		OS << typeName << "() {}\n";
	}
	if (llvm::count_if(methods, [&](mlir::Value value) -> bool {
				auto casted = value.getDefiningOp<mlir::rlc::FunctionOp>();
				if (casted == nullptr)
					return false;
				return casted.getUnmangledName() == "drop";
			}) == 0)
	{
		OS << "~" << typeName << "() {}\n";
	}
}

static void printTypeDefinition(
		mlir::Type type,
		llvm::raw_ostream& OS,
		llvm::SetVector<mlir::Value>& methods,
		mlir::rlc::ModuleBuilder& builder)
{
	llvm::TypeSwitch<mlir::Type>(type)
			.Case([&](mlir::rlc::AlternativeType alternative) {
				auto name = mlir::rlc::cName(alternative.getMangledName());
				OS << "struct " << name << " {\n";

				OS.indent(2);
				OS << "union _Content" << name << "{\n";

				OS.indent(4);
				OS << "#ifdef __cplusplus\n";
				OS << "_Content" << name << "() {};\n";
				OS << "~_Content" << name << "() {};\n";
				OS << "#endif\n";
				for (auto field : llvm::enumerate(alternative.getUnderlying()))
				{
					OS.indent(4);
					printTypeField(
							(llvm::Twine("field") + llvm::Twine(field.index())).str(),
							field.value(),
							OS);
					OS << ";\n";
				}
				OS.indent(2);
				OS << "} content;\n";
				OS.indent(2);
				OS << "int64_t active_index;\n";

				OS << "#ifdef __cplusplus\n";
				printMethodsOfType(type, OS, methods, builder, true);
				printSpecialFunctions(name, OS, methods);
				OS << "#endif\n";

				OS << "};\n";
			})
			.Case([&](mlir::rlc::ClassType Class) {
				auto name = mlir::rlc::cName(Class.mangledName());
				OS << "typedef union " << name << " {\n";

				OS << "struct _Content" << name << " {\n";
				// a class without fields takes one byte
				if (Class.getMembers().empty())
					OS << "  char _empty;\n";
				for (auto field : Class.getMembers())
				{
					OS.indent(4);
					printTypeField(
							mlir::rlc::cName(field.getName()), field.getType(), OS);
					OS << ";\n";
				}
				OS.indent(2);
				OS << "} content;\n";

				OS << "#ifdef __cplusplus\n";
				printMethodsOfType(type, OS, methods, builder, true);
				printSpecialFunctions(name, OS, methods);
				OS << "#endif\n";

				OS << "} " << name << ";\n";
			})
			.Case<
					mlir::rlc::IntegerType,
					mlir::rlc::BoolType,
					mlir::rlc::FloatType,
					mlir::rlc::StringLiteralType,
					mlir::rlc::OwningPtrType,
					mlir::rlc::ReferenceType,
					mlir::rlc::IntegerLiteralType,
					mlir::rlc::ValueLiteralType,
					mlir::rlc::ArrayType,
					mlir::rlc::VoidType,
					mlir::FunctionType>([&](auto) {	 // Pass, already defined by C
			})
			.Default([](auto type) {
				type.dump();
				llvm_unreachable(
						"while emitting c header, recieved  a unexpected type");
			});
}

std::string rlc::trivialCopyDefinition(
		llvm::StringRef name, mlir::FunctionType type)
{
	std::string result;
	llvm::raw_string_ostream os(result);
	os << "static inline void " << name << "(";
	printTypeField(pointerName("self", type.getInput(0)), type.getInput(0), os);
	os << ", ";
	printTypeField(
			pointerName("other", type.getInput(1)), type.getInput(1), os);
	os << ") { ";
	if (auto index = mlir::rlc::trivialCopyMemberIndex(type))
		os << "memmove((void *)&self->content, (const void *)other, "
					"sizeof(self->content.field" << *index << ")); self->active_index = "
			 << *index << "; ";
	else
		os << "if (self != other) memcpy((void *)self, (const void *)other, "
					"sizeof(*self)); ";
	os << "}\n";
	return result;
}

static void printFunctionSignature(
		llvm::StringRef originalName,
		bool isMemberFunction,
		llvm::StringRef cShortName,
		mlir::FunctionType type,
		llvm::ArrayRef<llvm::StringRef> originalNames,
		llvm::raw_ostream& OS,
		bool trivialCopy = false)
{
	mlir::rlc::ParameterNames parameters(originalNames, mlir::rlc::cName);
	auto fieldNames = parameters.get();
	std::string name =
			mlir::rlc::mangledName(originalName, isMemberFunction, type);
	OS << "#ifdef RLC_GET_FUNCTION_DECLS\n";
	if (trivialCopy)
		OS << "static inline ";
	OS << "void ";
	OS << name << "(";

	if (not type.getResults().empty() and
			not mlir::isa<mlir::rlc::VoidType>(type.getResults()[0]))
	{
		printTypeField(
				pointerName("__result", type.getResults().front()),
				type.getResults().front(),
				OS);

		if (fieldNames.size() != 0)
			OS << ", ";
	}

	for (size_t index = 0; index < fieldNames.size(); index++)
	{
		printTypeField(
				pointerName(fieldNames[index], type.getInput(index)),
				type.getInput(index),
				OS);

		if (index + 1 < fieldNames.size())
			OS << ", ";
	}
	OS << ");\n";
	OS << "#endif\n\n";

	OS << "#ifdef RLC_VISIT_FUNCTION\n";

	OS << "#define RLC_ARGUMENTS_COUNT " << type.getInputs().size() << "\n";

	OS << "#define RLC_ARGUMENTS ";
	size_t I = 0;
	for (auto [type, name] : llvm::zip(type.getInputs(), fieldNames))
	{
		I++;
		printTypeField(pointerName(name, type), type, OS);
		if (I != fieldNames.size())
			OS << ", ";
	}
	OS << "\n";

	OS << "RLC_VISIT_FUNCTION(" << originalName << ", " << name << ", ";
	OS << mlir::rlc::cName(cShortName);
	OS << ", ";
	if (type.getResults().empty())
		OS << "void ";
	else
		printTypeField("", type.getResults().front(), OS);
	OS << ", ";

	I = 0;
	for (auto name : fieldNames)
	{
		I++;
		OS << " " << name;
		if (I != fieldNames.size())
			OS << ", ";
	}
	OS << ")\n";
	OS << "#undef RLC_ARGUMENTS_COUNT\n";
	OS << "#undef RLC_ARGUMENTS\n";
	OS << "#endif\n\n";
}

static void printFunctionAndCanFunctionSignature(
		llvm::StringRef originalName,
		bool isMemberFunction,
		llvm::StringRef cShortName,
		mlir::FunctionType type,
		llvm::ArrayRef<llvm::StringRef> fieldNames,
		llvm::raw_ostream& OS,
		bool trivialCopy = false)
{
	printFunctionSignature(
			originalName, isMemberFunction, cShortName, type, fieldNames, OS, trivialCopy);
	auto canType = mlir::FunctionType::get(
			type.getContext(),
			type.getInputs(),
			{ mlir::rlc::BoolType::get(type.getContext()) });
	printFunctionSignature(
			("can_" + originalName).str(),
			isMemberFunction,
			("can_" + cShortName).str(),
			canType,
			fieldNames,
			OS);
}

void rlc::rlcToCHeader(mlir::ModuleOp Module, llvm::raw_ostream& OS)
{
	mlir::rlc::ModuleBuilder builder(Module);
	OS << "#ifdef __cplusplus\n";
	OS << "extern \"C\"{\n";
	OS << "#endif\n";
	OS << "#ifndef RLC_HEADER\n";
	OS << "#ifdef RLC_C_HEADER\n#undef RLC_C_HEADER\n#define RLC_HEADER\n";
	OS << R""""(
#include "stddef.h"
#include "stdint.h"
#define RLC_GET_FUNCTION_DECLS
#define RLC_GET_TYPE_DECLS
#endif
)"""";
	OS << "#endif\n";

	OS << "#ifdef RLC_GET_TYPE_DECLS\n";
	for (auto type : postOrderTypes(Module))
		printTypeDecl(type, OS);

	OS << "#undef RLC_GET_TYPE_DECLS\n";
	OS << "#endif\n\n";

	OS << "#ifdef RLC_TYPE\n";
	for (auto type : postOrderTypes(Module))
		if (auto casted = mlir::dyn_cast<mlir::rlc::ClassType>(type))
			OS << "RLC_TYPE(" << mlir::rlc::cName(casted.getName()) << ")\n";
	OS << "#undef RLC_TYPE\n";
	OS << "#endif\n\n";

	for (auto fun : Module.getOps<mlir::rlc::FunctionOp>())
	{
		if (fun.isInternal())
			continue;
		if (fun.getUnmangledName() == "main")
			continue;
		std::string cShortName =
				((not fun.getFunctionType().getInputs().empty() and
					mlir::isa<mlir::rlc::ClassType>(
							fun.getFunctionType().getInputs().front()))
						 ? mlir::cast<mlir::rlc::ClassType>(
									 fun.getFunctionType().getInputs().front())
											 .getName() +
									 "_" + fun.getUnmangledName()
						 : fun.getUnmangledName())
						.str();

		printFunctionAndCanFunctionSignature(
				fun.getUnmangledName(),
				fun.getIsMemberFunction(),
				cShortName,
				fun.getFunctionType(),
				fun.getArgNames(),
				OS,
				mlir::rlc::isTrivialCopy(fun));
	}

	for (auto fun : Module.getOps<mlir::rlc::ActionFunction>())
	{
		printFunctionAndCanFunctionSignature(
				fun.getUnmangledName(),
				false,
				(fun.getClassType().getName() + "_" + fun.getUnmangledName()).str(),
				fun.getFunctionType(),
				fun.getArgNames(),
				OS);

		using ActionKey = std::pair<std::string, const void*>;
		std::set<ActionKey> alreadyAdded;
		for (const auto type : fun.getActions())
		{
			auto* action = builder.actionFunctionValueToActionStatement(type).front();
			auto casted = mlir::cast<mlir::rlc::ActionStatement>(action);
			ActionKey key(casted.getName(), type.getAsOpaquePointer());
			if (alreadyAdded.contains(key))
				continue;

			alreadyAdded.insert(key);

			auto castedType = mlir::cast<mlir::FunctionType>(type.getType());
			llvm::SmallVector<mlir::StringRef, 2> attrs({ "self" });
			for (auto attr : casted.getDeclaredNames())
				attrs.push_back(attr);

			printFunctionAndCanFunctionSignature(
					casted.getName(),
					true,
					(fun.getClassType().getName() + "_" + casted.getName()).str(),
					castedType,
					attrs,
					OS);
		}

		printFunctionAndCanFunctionSignature(
				"is_done",
				true,
				(fun.getClassType().getName() + "_is_done").str(),
				fun.getIsDoneFunctionType(),
				{ "arg0" },
				OS);
	}

	OS << "#ifdef RLC_GET_FUNCTION_DECLS\n";
	OS << "#undef RLC_GET_FUNCTION_DECLS\n";
	OS << "#endif\n\n";

	OS << "#ifdef RLC_VISIT_FUNCTION\n";
	OS << "#undef RLC_VISIT_FUNCTION\n";
	OS << "#endif\n";

	// keyed in program order, so the generated header does not depend on
	// the addresses of the types
	llvm::MapVector<mlir::Type, llvm::SetVector<mlir::Value>> typeToMethods;
	for (auto op : Module.getOps<mlir::rlc::FunctionOp>())
		if (op.getIsMemberFunction() and not op.isInternal() and
				(mlir::isa<mlir::rlc::ClassType>(op.getArgumentTypes()[0]) or
				 mlir::isa<mlir::rlc::AlternativeType>(op.getArgumentTypes()[0])))
		{
			typeToMethods[op.getArgumentTypes()[0]].insert(op);
		}

	for (auto op : Module.getOps<mlir::rlc::ActionFunction>())
		typeToMethods[op.getClassType()].insert(
				op.getResult());

	OS << "#ifdef RLC_GET_TYPE_DEFS\n";
	for (auto type : postOrderTypes(Module))
		printTypeDefinition(
				type, OS, typeToMethods[type], builder);

	// The declarations above only see forward declarations. sizeof needs
	// the complete definitions, before the C++ and Godot methods call us.
	OS << "#include <string.h>\n";
	for (auto fun : Module.getOps<mlir::rlc::FunctionOp>())
		if (!fun.isInternal() && mlir::rlc::isTrivialCopy(fun))
			OS << trivialCopyDefinition(
					fun.getMangledName(), fun.getFunctionType());

	OS << "#ifdef __cplusplus\n";
	OS << "}\n";
	OS << "#endif\n";

	OS << "#ifdef __cplusplus\n";
	for (auto& pair : typeToMethods)
		printMethodsOfType(
				pair.first,
				OS,
				pair.second,
				builder,
				false);
	OS << "#endif\n";

	for (auto alias : Module.getOps<mlir::rlc::TypeAliasOp>())
	{
		// a class instantiated with values already has the name of its alias
		if (mlir::isa<mlir::rlc::ClassType>(alias.getAliased()) and
				mlir::rlc::typeToMangled(alias.getAliased()) == alias.getName())
			continue;
		if (mlir::isa<mlir::rlc::ClassType>(alias.getAliased()))
			OS << "typedef " << typeToString(alias.getAliased()) << " "
				 << mlir::rlc::cName(alias.getName()) << ";\n";
		else if (mlir::isa<mlir::rlc::AlternativeType>(alias.getAliased()))
			OS << "typedef " << typeToString(alias.getAliased()) << " "
				 << mlir::rlc::cName(alias.getName()) << ";\n";
		else
			OS << "typedef " << typeToString(alias.getAliased()) << " "
				 << mlir::rlc::cName(alias.getName()) << ";\n";
	}

	OS << "#ifdef __cplusplus\n";
	for (auto op : Module.getOps<mlir::rlc::FunctionOp>())
		if (not op.isDeclaration() and not op.isInternal() and
				(not op.getIsMemberFunction() or
				 (not mlir::isa<mlir::rlc::ClassType>(op.getArgumentTypes()[0]) and
					not mlir::isa<mlir::rlc::AlternativeType>(op.getArgumentTypes()[0]))))
		{
			printCPPOverload(
					OS,
					op.getFunctionType(),
					op.getUnmangledName(),
					op.getMangledName(),
					op.getArgNames(),
					builder);
			if (not op.getPrecondition().empty())
				printCPPOverloadPrecondition(
						OS,
						op.getFunctionType(),
						op.getUnmangledName(),
						op.getCanFunctionMangledName(),
						op.getArgNames(),
						builder);
		}

	for (auto op : Module.getOps<mlir::rlc::ActionFunction>())
		printCPPOverload(
				OS,
				op.getFunctionType(),
				op.getUnmangledName(),
				op.getMangledName(),
				op.getArgNames(),
				builder);
	OS << "#endif\n";

	OS << "#undef RLC_GET_TYPE_DEFS\n";
	OS << "#endif\n\n";
}

static bool needsToBeEmitted(mlir::Type type)
{
	return not(
			mlir::isa<mlir::rlc::ArrayType>(type) or
			mlir::isa<mlir::FunctionType>(type) or
			mlir::isa<mlir::rlc::OwningPtrType>(type) or
			mlir::isa<mlir::rlc::IntegerType>(type) or
			mlir::isa<mlir::rlc::BoolType>(type) or
			mlir::isa<mlir::rlc::StringLiteralType>(type) or
			mlir::isa<mlir::rlc::FloatType>(type) or
			mlir::isa<mlir::rlc::VoidType>(type) or
			mlir::rlc::isTemplateType(type).succeeded());
}

static std::string unmangledName(
		mlir::Value op, mlir::rlc::ModuleBuilder& builder)
{
	if (auto casted = mlir::dyn_cast<mlir::rlc::FunctionOp>(op.getDefiningOp()))
	{
		return casted.getUnmangledName().str();
	}
	if (auto casted =
					mlir::dyn_cast<mlir::rlc::ActionFunction>(op.getDefiningOp()))
	{
		if (casted.getIsDoneFunction() == op)
			return "is_done";

		if (casted.getResult() == op)
			return casted.getUnmangledName().str();

		if (auto maybeStatement =
						mlir::dyn_cast_or_null<mlir::rlc::ActionStatement>(
								builder.actionFunctionValueToActionStatement(op).front());
				maybeStatement)
			return maybeStatement.getName().str();
	}
	llvm_unreachable("unrechable");
	return "";
}

static bool isMemberFunction(mlir::Value op, mlir::rlc::ModuleBuilder& builder)
{
	if (auto casted = mlir::dyn_cast<mlir::rlc::FunctionOp>(op.getDefiningOp()))
	{
		return casted.getIsMemberFunction();
	}
	if (auto casted =
					mlir::dyn_cast<mlir::rlc::ActionFunction>(op.getDefiningOp()))
	{
		// they are all member functions except the entry point
		return casted.getResult() != op;
	}
	llvm_unreachable("unrechable");
	return "";
}

static bool unhandledType(mlir::Type t)
{
	return mlir::isa<mlir::rlc::OwningPtrType>(t) or
				 mlir::isa<mlir::rlc::ArrayType>(t);
};

llvm::StringRef godotVariantBuiltinTypesName(mlir::Type type)
{
	if (mlir::isa<mlir::rlc::StringLiteralType>(type))
		return "godot::Variant::STRING";
	if (mlir::isa<mlir::rlc::BoolType>(type))
		return "godot::Variant::BOOL";
	if (mlir::isa<mlir::rlc::IntegerType>(type))
		return "godot::Variant::INT";
	if (mlir::isa<mlir::rlc::FloatType>(type))
		return "godot::Variant::FLOAT";

	llvm_unreachable("no kwown type");
	return "TYPEUNWKOWN";
}

static void emitGodotFunction(
		llvm::ArrayRef<mlir::FunctionType> overloadTypes,
		llvm::StringRef name,
		llvm::raw_ostream& OS,
		mlir::rlc::ModuleBuilder& builder,
		llvm::ArrayRef<bool> memberFunctions)
{
	if (name.starts_with("_") or name == "main")
		return;
	OS << "godot::Variant RLCLib::RLC_" << name
		 << "(const godot::Variant **args, GDExtensionInt arg_count, "
				"GDExtensionCallError "
				"&error){\n";

	for (auto [overload, isMemberFunction] :
			 llvm::zip(overloadTypes, memberFunctions))
	{
		if (overload == nullptr)
			continue;
		auto fType = overload;
		if (llvm::any_of(fType.getInputs(), unhandledType))
			continue;
		bool isVoid = fType.getNumResults() == 0 or
									mlir::isa<mlir::rlc::VoidType>(fType.getResults().front());
		if (not isVoid and unhandledType(fType.getResult(0)))
			continue;
		OS << "if (arg_count == " << fType.getNumInputs();

		for (size_t I = 0; I < fType.getNumInputs(); I++)
		{
			auto type = mlir::rlc::decayCtxFrmType(fType.getInput(I));
			if (mlir::isa<mlir::rlc::ClassType>(type) or
					mlir::isa<mlir::rlc::AlternativeType>(type))
				OS << " && godot::Object::cast_to<RLC"
					 << typeToString(fType.getInput(I), false) << ">(*((godot::Ref<RLC"
					 << typeToString(fType.getInput(I), false) << ">)(*(args[" << I
					 << "]))))";
			else
				OS << " && (*(args[" << I
					 << "])).get_type() == " << godotVariantBuiltinTypesName(type);
		}

		OS << ") {\n";

		for (size_t I = 0; I < fType.getNumInputs(); I++)
		{
			auto type = mlir::rlc::decayCtxFrmType(fType.getInput(I));
			if (mlir::isa<mlir::rlc::ClassType>(type) or
					mlir::isa<mlir::rlc::AlternativeType>(type))
				continue;

			if (mlir::isa<mlir::rlc::StringLiteralType>(type))
			{
				OS << "auto tmp" << I << "= ";
				OS << "(*(args[" << I << "])).operator godot::String()\n;";
				OS << "auto tmp2" << I << "= tmp" << I << ".utf8();\n";
				OS << "char* arg" << I << "= const_cast<char*>(tmp2" << I
					 << ".get_data());\n";
				continue;
			}
			OS << "auto arg" << I << "= ";
			OS << "((" << typeToString(fType.getInput(I), false) << ")(*(args[" << I
				 << "])));\n ";
		}

		if (not isVoid)
		{
			if (mlir::isa<mlir::rlc::ClassType>(fType.getResult(0)) or
					mlir::isa<mlir::rlc::AlternativeType>(fType.getResult(0)))
			{
				OS << typeToString(fType.getResult(0), false) << "* mallocated = ("
					 << typeToString(fType.getResult(0), false) << "*) malloc(sizeof("
					 << typeToString(fType.getResult(0), false) << "));\n";
				OS << "godot::Ref<RLC" << typeToString(fType.getResult(0), false)
					 << "> to_return;\n";
				OS << "to_return.instantiate();\n";
				OS << "godot::Object::cast_to<RLC"
					 << typeToString(fType.getResult(0), false)
					 << ">(*to_return)->setNonOwning(mallocated);\n";
			}
			else
			{
				OS << typeToString(fType.getResult(0), false) << " to_return;\n";
			}
		}

		OS << mlir::rlc::mangledName(name, isMemberFunction, overload) << "(";
		if (not isVoid)
		{
			if (not mlir::isa<mlir::rlc::ClassType>(fType.getResult(0)) and
					not mlir::isa<mlir::rlc::AlternativeType>(fType.getResult(0)))
				OS << "&to_return";
			else
				OS << "mallocated";
			if (fType.getNumInputs() != 0)
				OS << ",";
		}

		for (size_t I = 0; I < fType.getNumInputs(); I++)
		{
			auto type = mlir::rlc::decayCtxFrmType(fType.getInput(I));
			if (mlir::isa<mlir::rlc::ClassType>(type) or
					mlir::isa<mlir::rlc::AlternativeType>(type))
				OS << "(godot::Object::cast_to<RLC"
					 << typeToString(fType.getInput(I), false) << ">(*((godot::Ref<RLC"
					 << typeToString(fType.getInput(I), false) << ">)(*(args[" << I
					 << "]))))->content)";
			else
				OS << "&arg" << I;
			if (I + 1 < fType.getNumInputs())
				OS << ", ";
		}

		OS << ");\n";
		if (isVoid)
			OS << "return godot::Variant();\n";
		else if (
				auto casted =
						llvm::dyn_cast<mlir::rlc::ReferenceType>(fType.getResult(0)))
		{
			auto underlying = casted.getUnderlying();

			if (not mlir::isa<mlir::rlc::ClassType>(underlying) and
					not mlir::isa<mlir::rlc::AlternativeType>(underlying))
			{
				OS << "return *to_return;\n";
			}
			else
			{
				OS << "godot::Ref<RLC" << typeToString(underlying, false)
					 << "> real_return;\n";
				OS << "real_return.instantiate();\n";
				OS << "godot::Object::cast_to<RLC" << typeToString(underlying, false)
					 << ">(*real_return)->setNonOwning(to_return);\n";
				OS << "return real_return;\n";
			}
		}
		else if (
				auto casted =
						llvm::dyn_cast<mlir::rlc::StringLiteralType>(fType.getResult(0)))
		{
			OS << "return godot::String(to_return);\n";
		}
		else
		{
			auto type = fType.getResult(0);
			OS << "return to_return;\n";
		}
		OS << "}\n";
	}

	OS << "return godot::Variant();";
	OS << "}\n";
}

void rlc::rlcToGodot(mlir::ModuleOp Module, llvm::raw_ostream& OS)
{
	OS << "#define RLC_GET_TYPE_DECLS\n";
	OS << "#define RLC_GET_FUNCTION_DECLS\n";

	rlcToCHeader(Module, OS);
	mlir::rlc::ModuleBuilder builder(Module);

	OS << "#ifdef RLC_GODOT\n";
	OS << "#undef RLC_GODOT\n";
	for (auto type : postOrderTypes(Module))
	{
		if (not needsToBeEmitted(type) or mlir::isa<mlir::rlc::ReferenceType>(type))
			continue;
		auto wrapperNameString = "RLC" + nonArrayTypeToString(type, false);
		const auto* wrapperName = wrapperNameString.c_str();
		OS << llvm::format(
				R"""""(
class %s: public godot::RefCounted {
  GDCLASS(%s, godot::RefCounted);

public:
  using ContentType = %s;
  ContentType* content;
  bool isOwning;
  
  void setOwning(ContentType* newPtr) {
    isOwning = true;
    content = newPtr;
}

  void setNonOwning(ContentType* newPtr) {
    isOwning = false;
    content = newPtr;
}

  %s() {}
  ~%s() { if (isOwning) delete content; }

  static void _bind_methods() {
)""""",
				wrapperName,
				wrapperName,
				nonArrayTypeToString(type, false).c_str(),
				wrapperName,
				wrapperName,
				wrapperName);

		OS << "godot::ClassDB::bind_static_method(\"RLC"
			 << nonArrayTypeToString(type, false).c_str()
			 << "\",godot::D_METHOD(\"make\"), &" << wrapperName << "::make);\n";

		if (auto casted = mlir::dyn_cast<mlir::rlc::ClassType>(type))
		{
			OS << "godot::ClassDB::bind_method(godot::D_METHOD(\"get_member\"), &"
				 << wrapperName << "::get_member);\n";
			OS << "godot::ClassDB::bind_method(godot::D_METHOD(\"set_member\"), &"
				 << wrapperName << "::set_member);\n";
			OS << "godot::ClassDB::bind_method(godot::D_METHOD(\"members_count\"), &"
				 << wrapperName << "::members_count);\n";
			for (auto field : casted.getMembers())
			{
				auto type = field.getType();
				auto name = field.getName();
				if (unhandledType(type) or name.starts_with("_"))
					continue;

				OS << "godot::ClassDB::bind_method(godot::D_METHOD(\"get_" << name
					 << "\"), &" << wrapperName << "::get_" << name << ");\n";

				if (mlir::isa<mlir::rlc::ClassType>(type) or
						mlir::isa<mlir::rlc::AlternativeType>(type))
					continue;
				OS << "godot::ClassDB::bind_method(godot::D_METHOD(\"set_" << name
					 << "\"), &" << wrapperName << "::set_" << name << ");\n";
			}
		}
		else if (auto casted = mlir::dyn_cast<mlir::rlc::AlternativeType>(type))
		{
			OS << "godot::ClassDB::bind_method(godot::D_METHOD(\"unwrap\"), &"
				 << wrapperName << "::unwrap);\n";
			OS << "godot::ClassDB::bind_method(godot::D_METHOD(\"assign\"), &"
				 << wrapperName << "::assign);\n";
			for (auto type : casted.getUnderlying())
			{
				if (unhandledType(type))
					continue;

				auto name = mlir::rlc::typeToMangled(type);
				OS << "godot::ClassDB::bind_method(godot::D_METHOD(\"get_" << name
					 << "\"), &" << wrapperName << "::get_" << name << ");\n";

				if (mlir::isa<mlir::rlc::ClassType>(type) or
						mlir::isa<mlir::rlc::AlternativeType>(type))
					continue;
				OS << "godot::ClassDB::bind_method(godot::D_METHOD(\"set_" << name
					 << "\"), &" << wrapperName << "::set_" << name << ");\n";
			}
		}

		OS << "}\n";

		OS << "static godot::Ref<" << wrapperName << ">" << " make() {\n";

		OS << "godot::Ref<" << wrapperName << "> to_return;\n";
		OS << "to_return.instantiate();\n";
		OS << "godot::Object::cast_to<RLC" << typeToString(type, false)
			 << ">(*to_return)->setOwning(new "
			 << nonArrayTypeToString(type, false).c_str() << ");\n";
		OS << "return to_return;\n}\n";

		if (auto casted = mlir::dyn_cast<mlir::rlc::ClassType>(type))
		{
			for (auto field : casted.getMembers())
			{
				auto name = field.getName();
				auto type = field.getType();
				if (unhandledType(type) or name.starts_with("_"))
					continue;

				if (mlir::isa<mlir::rlc::ClassType>(type) or
						mlir::isa<mlir::rlc::AlternativeType>(type))
				{
					OS << "godot::Ref<RLC" << typeToString(type, false) << ">" << " get_"
						 << name << "() {\n";

					OS << "godot::Ref<RLC" << typeToString(type, false)
						 << "> to_return;\n";
					OS << "to_return.instantiate();\n";
					OS << "godot::Object::cast_to<RLC" << typeToString(type, false)
						 << ">(*to_return)->setNonOwning(&content->content." << mlir::rlc::cName(name)
						 << ");\n";
					OS << "return to_return;\n}\n";
				}
				else
				{
					OS << typeToString(type, false) << " get_" << name << "() {\n";
					OS << "return content->content." << mlir::rlc::cName(name) << ";\n}\n";

					OS << "void set_" << name << "(" << typeToString(type, false)
						 << " newVal) {\n";
					OS << "content->content." << mlir::rlc::cName(name) << " =newVal;\n}\n";
				}
			}

			OS << "godot::Variant get_member(int64_t index) {\n";
			for (auto pair : llvm::enumerate(casted.getMembers()))
			{
				auto type = pair.value().getType();
				auto name = pair.value().getName();
				if (unhandledType(type) or name.starts_with("_"))
					continue;

				OS << "if (index == " << pair.index() << ")\n";
				OS << "return get_" << name << "();\n";
			}
			OS << "return nullptr;\n}\n";

			OS << "godot::Variant members_count() {\n";
			OS << "return " << casted.getMembers().size() << ";\n}\n";

			OS << "void set_member(int64_t index, godot::Variant newVar) "
						"{\n";
			for (auto pair : llvm::enumerate(casted.getMembers()))
			{
				auto type = pair.value().getType();
				auto name = pair.value().getName();
				if (unhandledType(type) or name.starts_with("_"))
					continue;

				OS << "if (index == " << pair.index() << ")\n";

				if (mlir::isa<mlir::rlc::ClassType>(type) or
						mlir::isa<mlir::rlc::AlternativeType>(type))
					OS << "content->content." << mlir::rlc::cName(name) << "= *(godot::Object::cast_to<RLC"
						 << typeToString(type, false) << ">(newVar)->content);\n";
				else
					OS << "set_" << name << "((" << typeToString(type, false)
						 << ")newVar);\n";
			}
			OS << "\n}\n";
		}

		if (auto casted = mlir::dyn_cast<mlir::rlc::AlternativeType>(type))
		{
			for (auto pair : llvm::enumerate(casted.getUnderlying()))
			{
				auto type = pair.value();
				if (unhandledType(type))
					continue;

				auto index = pair.index();
				auto name = mlir::rlc::typeToMangled(type);
				if (mlir::isa<mlir::rlc::ClassType>(type) or
						mlir::isa<mlir::rlc::AlternativeType>(type))
				{
					OS << "godot::Variant get_" << name << "() {\n";

					OS << "if (content->active_index != " << index
						 << ") return nullptr;\n";
					OS << "godot::Ref<RLC" << typeToString(type, false)
						 << "> to_return;\n";
					OS << "to_return.instantiate();\n";
					OS << "godot::Object::cast_to<RLC" << typeToString(type, false)
						 << ">(*to_return)->setNonOwning(&content->content.field" << index
						 << ");\n";
					OS << "return to_return;\n}\n";
				}
				else
				{
					OS << "godot::Variant  get_" << name << "() {\n";

					OS << "if (content->active_index != " << index
						 << ") return nullptr;\n";
					OS << "return content->content.field" << index << ";\n}\n";

					OS << "void set_" << name << "(" << typeToString(type, false)
						 << " newVal) {\n";
					OS << "if (content->active_index == " << index << ") \n";
					OS << "content->content.field" << index << " =newVal;\n}\n";
				}
			}

			OS << "godot::Variant unwrap() {\n";
			for (auto pair : llvm::enumerate(casted.getUnderlying()))
			{
				auto type = pair.value();
				if (unhandledType(type))
					continue;

				auto name = mlir::rlc::typeToMangled(type);
				OS << "if(auto candidate = get_" << name << "())\n";
				OS << "return candidate;\n";
			}
			OS << "return nullptr;\n}\n";

			OS << "void assign(godot::Variant other) {\n";
			for (auto pair : llvm::enumerate(casted.getUnderlying()))
			{
				auto type = pair.value();
				if (unhandledType(type))
					continue;

				auto isUserDefiend = mlir::isa<mlir::rlc::ClassType>(type) or
														 mlir::isa<mlir::rlc::AlternativeType>(type);
				auto name = mlir::rlc::typeToMangled(type);
				if (isUserDefiend)
				{
					OS << "if(auto casted = godot::Object::cast_to<RLC"
						 << typeToString(type, false) << ">(other)){\n";
					OS << "*content = *((*casted).content);\n";
				}
				else
				{
					OS << " if (other.get_type() == "
						 << godotVariantBuiltinTypesName(type);
					OS << "){\n*content = (" << name << "&) other;\n";
				}
				OS << "return;}\n";
			}
			OS << "ERR_PRINT(\"could not assign, right hand side of assigment was "
						"not a member of the alternative\");\n}\n";
		}

		OS << "};\n";
	}

	OS << R"""""(
class RLCLib: public godot::Object {
  GDCLASS(RLCLib, godot::Object);

public:
  static void _bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("_init"), &RLCLib::_init);
)""""";

	for (const auto& pair : builder.getSymbolTable().allDirectValues())
	{
		if (pair.first().starts_with("_") or pair.first() == "main")
			continue;
		if (llvm::all_of(pair.second, [](mlir::Value v) {
					if (v.getDefiningOp<mlir::rlc::ConstantGlobalOp>())
						return true;
					auto casted = v.getDefiningOp<mlir::rlc::FunctionOp>();
					return casted and casted.isDeclaration();
				}))
			continue;
		OS << "godot::ClassDB::bind_vararg_method(godot::METHOD_FLAGS_DEFAULT, \""
			 << pair.first() << "\", &RLCLib::RLC_" << pair.first() << ");\n";
		OS << "godot::ClassDB::bind_vararg_method(godot::METHOD_FLAGS_DEFAULT, "
					"\"can_"
			 << pair.first() << "\", &RLCLib::RLC_can_" << pair.first() << ");\n";
	}

	OS << R"""""(
  }

  RLCLib() {}

  void _init() {}
)""""";

	for (const auto& pair : builder.getSymbolTable().allDirectValues())
	{
		if (pair.first().starts_with("_") or pair.first() == "main")
			continue;
		if (llvm::all_of(pair.second, [](mlir::Value v) {
					if (v.getDefiningOp<mlir::rlc::ConstantGlobalOp>())
						return true;
					auto casted = v.getDefiningOp<mlir::rlc::FunctionOp>();
					return casted and casted.isDeclaration();
				}))
			continue;
		OS << "godot::Variant RLC_" << pair.first()
			 << "(const godot::Variant **args, GDExtensionInt arg_count, "
					"GDExtensionCallError &error);\n";
		OS << "godot::Variant RLC_can_" << pair.first()
			 << "(const godot::Variant **args, GDExtensionInt arg_count, "
					"GDExtensionCallError &error);\n";
	}

	OS << "};\n";

	auto* ctx = builder.getRewriter().getContext();
	for (const auto& pair : builder.getSymbolTable().allDirectValues())
	{
		llvm::SmallVector<bool, 4> memberFunctions;
		llvm::SmallVector<mlir::FunctionType, 4> overloads;
		llvm::SmallVector<mlir::FunctionType, 4> canOverloads;
		for (auto overload : pair.second)
		{
			if (overload.getDefiningOp<mlir::rlc::ConstantGlobalOp>())
				continue;
			if (auto casted = overload.getDefiningOp<mlir::rlc::FunctionOp>();
					casted and
					(casted.isInternal() or casted.getUnmangledName() == "main" or
					 casted.isDeclaration()))
				continue;

			memberFunctions.push_back(isMemberFunction(overload, builder));
			overloads.push_back(mlir::cast<mlir::FunctionType>(overload.getType()));
			if (auto casted = overload.getDefiningOp<mlir::rlc::FunctionOp>();
					casted and casted.getPrecondition().empty())
			{
				canOverloads.push_back(nullptr);
				continue;
			}
			if (pair.first() == "is_done")
			{
				canOverloads.push_back(nullptr);
				continue;
			}
			canOverloads.push_back(
					mlir::FunctionType::get(
							ctx,
							overloads.back().getInputs(),
							{ mlir::rlc::BoolType::get(ctx) }));
		}

		if (memberFunctions.empty())
			continue;

		emitGodotFunction(overloads, pair.first(), OS, builder, memberFunctions);
		emitGodotFunction(
				canOverloads,
				("can_" + pair.first()).str(),
				OS,
				builder,
				memberFunctions);
	}

	OS << R"""""(
/** GDNative Terminate **/
static void 
godot_gdnative_terminate() {
}

static void godot_nativescript_init() {
)""""";

	for (auto type : postOrderTypes(Module))
	{
		if (needsToBeEmitted(type) and
				not mlir::isa<mlir::rlc::ReferenceType>(type))
			OS << "godot::ClassDB::register_class<RLC" << typeToString(type, false)
				 << ">();\n";
	}

	OS << R"""""(
  godot::ClassDB::register_class<RLCLib>();
}
)""""";

	OS << "#endif\n";
}
