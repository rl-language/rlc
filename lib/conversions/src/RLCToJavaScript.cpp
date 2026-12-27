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

// Emits a JavaScript module that wraps a program compiled to WebAssembly with
// emscripten, or the TypeScript declarations of that module.
//
// JavaScript can only reach the values of the program through the memory of
// the WebAssembly module, so the wrapper reads and writes each field at its
// offset. Offsets and sizes come from the data layout of the target attached
// to the module, the one the backend uses to generate the WebAssembly: each
// type is converted to its LLVM type, as code generation does, and the
// offset of each field follows from the size and the ABI alignment of the
// fields before it.
//
// Every function of the program receives pointers to its arguments, and a
// pointer to where it writes its result first. The wrapper allocates the
// arguments that are not values of the program, picks the overload whose
// parameters accept the arguments, checks the precondition of the overload
// and converts the result.

#include <map>

#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/MathExtras.h"
#include "llvm/Support/raw_ostream.h"
#include "mlir/Dialect/LLVMIR/LLVMTypes.h"
#include "mlir/Interfaces/DataLayoutInterfaces.h"
#include "mlir/Pass/Pass.h"
#include "rlc/dialect/MemberFunctionsTable.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/SymbolTable.h"
#include "rlc/dialect/TrivialCopy.hpp"
#include "rlc/dialect/Types.hpp"
#include "rlc/dialect/Visits.hpp"
#include "rlc/dialect/conversion/TypeConverter.h"

namespace mlir::rlc
{
#define GEN_PASS_DEF_PRINTJAVASCRIPTPASS
#include "rlc/dialect/Passes.inc"
}	 // namespace mlir::rlc

namespace
{
	using namespace mlir::rlc;

	const char* runtimeSource =
#include "JavaScriptRuntime.inc"
			;

	// words that cannot name a JavaScript function or class. The interfaces in
	// stdlib/ui read the wrapper, so ui/emitter.rl knows these names too.
	const llvm::StringSet<> reservedWords = {
		"await",			"break",		"case",		 "catch",			"class",	"const",
		"continue",		"debugger", "default", "delete",		"do",			"else",
		"enum",				"export",		"extends", "false",			"finally", "for",
		"function",		"if",				"import",	 "in",				"instanceof", "new",
		"null",				"return",		"super",	 "switch",		"this",		"throw",
		"true",				"try",			"typeof",	 "var",				"void",		"while",
		"with",				"yield",		"let",		 "static",		"implements", "interface",
		"package",		"private",	"protected", "public",	"arguments", "eval",
		"undefined",	"NaN",			"Infinity",
		// a module that exports then is taken for a promise by import()
		"then",
	};

	// words that name a type in TypeScript, so they cannot name a class
	const llvm::StringSet<> reservedTypes = {
		"any",		"asserts", "bigint", "boolean",	 "infer",	 "keyof",	 "never",
		"number", "object",	 "readonly", "string", "symbol", "unique", "unknown",
	};

	// names the wrapper itself exports
	const llvm::StringSet<> runtimeExports = {
		"load",					"RLError", "PreconditionError", "DisposedError",
		"RLValue",			"RLArray", "RLAlternative",			"RLEnum",
	};

	// members every value of the program has in JavaScript, so members of the
	// program with these names are renamed
	// members of every wrapped value, of vectors, of alternatives and of
	// enums, and the static members of the classes
	const llvm::StringSet<> valueMembers = {
		"constructor", "dispose", "clone", "toString", "owned", "disposed",
		"__proto__",	 "valueOf", "toJSON", "then",
	};
	const llvm::StringSet<> vectorMembers = { "length", "at", "toArray" };
	const llvm::StringSet<> alternativeMembers = { "kind", "is", "as" };
	const llvm::StringSet<> enumMembers = { "name" };
	const llvm::StringSet<> staticMembers = {
		"name", "length", "prototype", "caller", "arguments", "call",
		"apply", "bind", "from",			"toString", "constructor",
	};

	std::string jsString(llvm::StringRef text)
	{
		std::string out = "\"";
		for (char c : text)
		{
			if (c == '"' or c == '\\')
				out += '\\';
			if (c == '\n')
			{
				out += "\\n";
				continue;
			}
			out += c;
		}
		out += "\"";
		return out;
	}

	// the name of a free function, class or alias of the program in JavaScript
	std::string exportedName(llvm::StringRef name)
	{
		if (reservedWords.contains(name) or runtimeExports.contains(name))
			return (name + "_").str();
		return name.str();
	}

	std::string exportedType(llvm::StringRef name)
	{
		if (reservedTypes.contains(name))
			return (name + "_").str();
		return exportedName(name);
	}

	mlir::Type stripped(mlir::Type type)
	{
		while (true)
		{
			if (auto casted = mlir::dyn_cast<FrameType>(type))
				type = casted.getUnderlying();
			else if (auto casted = mlir::dyn_cast<ContextType>(type))
				type = casted.getUnderlying();
			else if (auto casted = mlir::dyn_cast<AliasType>(type))
				type = casted.getUnderlying();
			else
				return type;
		}
	}

	bool isStringClass(mlir::Type type)
	{
		auto casted = mlir::dyn_cast<ClassType>(stripped(type));
		return casted and casted.getName() == "String" and
					 casted.getExplicitTemplateParameters().empty();
	}

	bool isVectorClass(mlir::Type maybeClass)
	{
		auto type = mlir::dyn_cast<ClassType>(stripped(maybeClass));
		if (not type or type.getName() != "Vector" or
				type.getExplicitTemplateParameters().size() != 1)
			return false;
		auto names = type.getMemberNames();
		return names.size() == 3 and names[0] == "_data" and names[1] == "_size";
	}

	struct Layout
	{
		uint64_t size = 0;
		uint64_t align = 1;
		llvm::SmallVector<uint64_t, 4> offsets;
	};

	struct Overload
	{
		std::string symbol;
		std::string canSymbol;
		llvm::SmallVector<mlir::Type, 4> params;
		llvm::SmallVector<std::string, 4> paramNames;
		mlir::Type result;	// nullptr when the function returns nothing
		// a trivial assignment, which has no symbol and is copied by the wrapper
		bool trivialCopy = false;
		mlir::FunctionType copyType;
	};

	class JavaScriptEmitter
	{
		public:
		JavaScriptEmitter(mlir::ModuleOp module, llvm::raw_ostream& output)
				: module(module),
					output(output),
					table(module),
					builder(module),
					dataLayout(mlir::DataLayout::closest(module))
		{
			registerConversions(converter, module);
		}

		mlir::LogicalResult emit(bool declarations)
		{
			if (mlir::failed(checkTarget()))
				return mlir::failure();
			if (mlir::failed(collect()))
				return mlir::failure();
			if (declarations)
				emitDeclarations();
			else
				emitModule();
			return mlir::success();
		}

		private:
		mlir::ModuleOp module;
		llvm::raw_ostream& output;
		// where the section being emitted is written
		std::string section;
		llvm::raw_string_ostream os{ section };
		MemberFunctionsTable table;
		ModuleBuilder builder;
		mlir::TypeConverter converter;
		mlir::DataLayout dataLayout;
		uint64_t pointerSize = 4;

		llvm::SmallVector<mlir::Type, 8> valueTypes;
		llvm::DenseMap<mlir::Type, Layout> layouts;
		llvm::DenseMap<mlir::Type, std::string> typeNames;
		llvm::StringMap<EnumDeclarationOp> enums;
		llvm::DenseMap<mlir::Type, ActionFunction> actions;
		llvm::DenseMap<mlir::Type, llvm::MapVector<llvm::StringRef, llvm::SmallVector<Overload, 2>>>
				methods;
		llvm::MapVector<
				std::string,
				llvm::SmallVector<Overload, 2>,
				std::map<std::string, unsigned>>
				functions;
		llvm::SmallVector<std::pair<std::string, mlir::Type>, 4> aliases;
		// descriptors of the types that are not classes, by type
		llvm::MapVector<mlir::Type, std::string> descriptors;
		std::string stringMaker;

		// ---- layout

		mlir::LogicalResult checkTarget()
		{
			bool hasLayout = llvm::any_of(module->getAttrs(), [](auto attribute) {
				return mlir::isa<mlir::DataLayoutSpecInterface>(attribute.getValue());
			});
			if (not hasLayout)
				return mlir::emitError(module.getLoc())
							 << "the JavaScript wrapper needs the data layout of the "
									"target, do not use --hide-dl";
			pointerSize = dataLayout.getTypeSize(
					mlir::LLVM::LLVMPointerType::get(module.getContext()));
			return mlir::success();
		}

		const Layout& layoutOf(mlir::Type type)
		{
			type = stripped(type);
			if (auto found = layouts.find(type); found != layouts.end())
				return found->second;
			Layout layout;
			auto converted = converter.convertType(type);
			assert(converted != nullptr);
			layout.size = dataLayout.getTypeSize(converted);
			layout.align = dataLayout.getTypeABIAlignment(converted);
			if (auto structType = mlir::dyn_cast<mlir::LLVM::LLVMStructType>(converted))
			{
				uint64_t offset = 0;
				for (auto field : structType.getBody())
				{
					if (not structType.isPacked())
						offset = llvm::alignTo(offset, dataLayout.getTypeABIAlignment(field));
					layout.offsets.push_back(offset);
					offset += dataLayout.getTypeSize(field);
				}
			}
			return layouts[type] = std::move(layout);
		}

		// the stride between the elements of an array of type
		uint64_t strideOf(mlir::Type type)
		{
			const auto& layout = layoutOf(type);
			return llvm::alignTo(layout.size, layout.align);
		}

		// ---- what is wrapped

		bool isSupported(mlir::Type type)
		{
			type = stripped(type);
			if (mlir::isa<IntegerType, FloatType, BoolType, StringLiteralType>(type))
			{
				if (auto integer = mlir::dyn_cast<IntegerType>(type))
					return integer.getSize() == 64 or integer.getSize() == 8;
				return true;
			}
			if (auto casted = mlir::dyn_cast<ClassType>(type))
				return typeNames.count(casted) != 0;
			if (auto casted = mlir::dyn_cast<AlternativeType>(type))
				return typeNames.count(casted) != 0;
			if (auto casted = mlir::dyn_cast<ArrayType>(type))
				return mlir::isa<IntegerLiteralType>(casted.getSize()) and
							 isSupported(casted.getUnderlying());
			if (auto casted = mlir::dyn_cast<OwningPtrType>(type))
				return true;
			return false;
		}

		bool isSupportedResult(mlir::Type type)
		{
			if (auto casted = mlir::dyn_cast<ReferenceType>(type))
				return isSupported(casted.getUnderlying()) and
							 not mlir::isa<OwningPtrType>(stripped(casted.getUnderlying()));
			return isSupported(type);
		}

		bool isSupportedParam(mlir::Type type)
		{
			return isSupported(type) and not mlir::isa<OwningPtrType>(stripped(type));
		}

		std::optional<Overload> makeOverload(
				llvm::StringRef symbol,
				mlir::FunctionType type,
				llvm::ArrayRef<std::string> names,
				bool isMethod,
				llvm::StringRef canSymbol)
		{
			Overload overload;
			overload.symbol = symbol.str();
			overload.canSymbol = canSymbol.str();
			for (auto [index, param] : llvm::enumerate(type.getInputs()))
			{
				if (isMethod and index == 0)
					continue;
				if (not isSupportedParam(param))
					return std::nullopt;
				overload.params.push_back(param);
				overload.paramNames.push_back(
						index < names.size() and not names[index].empty()
								? names[index]
								: ("arg" + llvm::Twine(index)).str());
			}
			if (type.getNumResults() != 0 and
					not mlir::isa<VoidType>(type.getResult(0)))
			{
				if (not isSupportedResult(type.getResult(0)))
					return std::nullopt;
				overload.result = type.getResult(0);
			}
			return overload;
		}

		static llvm::SmallVector<std::string, 4> argNames(
				llvm::ArrayRef<llvm::StringRef> names)
		{
			llvm::SmallVector<std::string, 4> out;
			for (auto name : names)
				out.push_back(sanitizedParam(name));
			return out;
		}

		static std::string sanitizedParam(llvm::StringRef name)
		{
			if (name.empty())
				return "";
			if (reservedWords.contains(name))
				return (name + "_").str();
			return name.str();
		}

		mlir::LogicalResult collect()
		{
			for (auto op : module.getOps<EnumDeclarationOp>())
				enums[op.getName()] = op;

			auto addValueType = [&](mlir::Type type) {
				if (typeNames.count(type))
					return;
				if (auto casted = mlir::dyn_cast<ClassType>(type))
				{
					if (casted.getName() == "PyObject")
						return;
					typeNames[casted] = exportedType(casted.mangledName());
					valueTypes.push_back(casted);
				}
				else if (auto casted = mlir::dyn_cast<AlternativeType>(type))
				{
					typeNames[casted] = exportedType(casted.getMangledName());
					valueTypes.push_back(casted);
				}
			};
			for (auto type : ::rlc::postOrderTypes(module))
				addValueType(type);
			// types that only appear in the signatures of actions, such as
			// bounded integers taken by an action statement. walk visits the
			// contained types first.
			for (auto action : module.getOps<ActionFunction>())
			{
				action.getMainActionType().walk(addValueType);
				for (auto value : action.getActions())
					value.getType().walk(addValueType);
			}

			for (auto action : module.getOps<ActionFunction>())
				actions[action.getClassType()] = action;

			collectFunctions();
			collectActions();

			for (auto alias : module.getOps<TypeAliasOp>())
			{
				if (mlir::isa<ClassType>(alias.getAliased()) and
						typeToMangled(alias.getAliased()) == alias.getName())
					continue;
				auto aliased =
						mlir::cast<AliasType>(alias.getDeclaredType()).getUnderlying();
				if (not isSupported(aliased))
					continue;
				aliases.emplace_back(exportedType(alias.getName()), aliased);
			}
			return mlir::success();
		}

		std::string canSymbolOf(FunctionOp op)
		{
			if (op.getPrecondition().empty())
				return "";
			auto canType = mlir::FunctionType::get(
					op.getContext(),
					op.getType().getInputs(),
					{ BoolType::get(op.getContext()) });
			return mangledName(
					"can_" + op.getUnmangledName().str(),
					op.getIsMemberFunction(),
					canType);
		}

		void addFunction(FunctionOp op)
		{
			auto names = argNames(op.getInfo().getArgNames());
			auto overload = makeOverload(
					op.getMangledName(),
					op.getFunctionType(),
					names,
					op.getIsMemberFunction(),
					canSymbolOf(op));
			if (not overload)
				return;
			if (isTrivialCopy(op))
			{
				overload->trivialCopy = true;
				overload->copyType = op.getFunctionType();
				overload->canSymbol = "";
			}

			if (not op.getIsMemberFunction())
			{
				functions[exportedName(op.getUnmangledName())].push_back(*overload);
				if (not op.getPrecondition().empty())
				{
					auto canType = mlir::FunctionType::get(
							op.getContext(),
							op.getType().getInputs(),
							{ BoolType::get(op.getContext()) });
					auto can = makeOverload(overload->canSymbol, canType, names, false, "");
					if (can)
						functions[exportedName("can_" + op.getUnmangledName().str())]
								.push_back(*can);
				}
				return;
			}

			auto self = stripped(op.getFunctionType().getInput(0));
			if (typeNames.count(self) == 0)
				return;
			methods[self][op.getUnmangledName()].push_back(*overload);
			if (not op.getPrecondition().empty())
			{
				auto canType = mlir::FunctionType::get(
						op.getContext(),
						op.getType().getInputs(),
						{ BoolType::get(op.getContext()) });
				if (auto can = makeOverload(overload->canSymbol, canType, names, true, ""))
					methods[self][canNameOf(op.getUnmangledName())].push_back(*can);
			}
		}

		llvm::StringRef canNameOf(llvm::StringRef name)
		{
			return ownedNames.insert(("can_" + name).str()).first->getKey();
		}

		void collectFunctions()
		{
			for (auto op : module.getOps<FunctionOp>())
			{
				if (op.isInternal())
					continue;
				// init and drop are called by the wrapper itself
				if (op.getIsMemberFunction())
				{
					auto self = op.getFunctionType().getInput(0);
					if (table.isInitFunction(self, op) or table.isDropFunction(self, op))
						continue;
				}
				addFunction(op);
			}
		}

		void collectActions()
		{
			auto* context = module.getContext();
			auto boolType = BoolType::get(context);
			for (auto op : module.getOps<ActionFunction>())
			{
				auto names = argNames(op.getInfo().getArgNames());
				auto mainType = op.getMainActionType();
				std::string can;
				if (not op.getPrecondition().empty())
					can = mangledName(
							"can_" + op.getUnmangledName().str(),
							op.getIsMemberFunction(),
							mlir::FunctionType::get(context, mainType.getInputs(), { boolType }));
				auto start = makeOverload(
						mangledName(op.getUnmangledName(), op.getIsMemberFunction(), mainType),
						mainType,
						names,
						false,
						can);
				if (start)
				{
					functions[exportedName(op.getUnmangledName())].push_back(*start);
					if (not can.empty())
						if (auto canOverload = makeOverload(
										can,
										mlir::FunctionType::get(
												context, mainType.getInputs(), { boolType }),
										names,
										false,
										""))
							functions[exportedName("can_" + op.getUnmangledName().str())]
									.push_back(*canOverload);
				}

				mlir::Type frame = op.getClassType();
				if (typeNames.count(frame) == 0)
					continue;
				for (auto value : op.getActions())
				{
					auto statement = mlir::cast<ActionStatement>(
							builder.actionFunctionValueToActionStatement(value).front());
					auto type = mlir::cast<mlir::FunctionType>(value.getType());
					llvm::SmallVector<std::string, 4> statementNames = { "self" };
					for (auto argument : statement.getInfo().getArguments())
						statementNames.push_back(sanitizedParam(argument.getName()));
					auto canType =
							mlir::FunctionType::get(context, type.getInputs(), { boolType });
					auto canSymbol =
							mangledName(("can_" + statement.getName()).str(), true, canType);
					auto action = makeOverload(
							mangledName(statement.getName(), true, type),
							type,
							statementNames,
							true,
							canSymbol);
					if (not action)
						continue;
					methods[frame][statement.getName()].push_back(*action);
					if (auto canOverload =
									makeOverload(canSymbol, canType, statementNames, true, ""))
						methods[frame][canNameOf(statement.getName())].push_back(*canOverload);
				}
				auto isDone = makeOverload(
						mangledName(
								"is_done",
								true,
								mlir::FunctionType::get(context, { frame }, { boolType })),
						mlir::FunctionType::get(context, { frame }, { boolType }),
						{ "self" },
						true,
						"");
				methods[frame]["is_done"].push_back(*isDone);
			}
		}

		std::string findStringMaker()
		{
			for (auto op : module.getOps<FunctionOp>())
			{
				auto type = op.getFunctionType();
				if (op.getUnmangledName() == "s" and not op.getIsMemberFunction() and
						type.getNumInputs() == 1 and
						mlir::isa<StringLiteralType>(type.getInput(0)) and
						type.getNumResults() == 1 and isStringClass(type.getResult(0)))
					return op.getMangledName();
			}
			return "";
		}

		// ---- JavaScript

		std::string descriptorOf(mlir::Type type)
		{
			type = stripped(type);
			if (auto integer = mlir::dyn_cast<IntegerType>(type))
				return integer.getSize() == 8 ? "__rl_Byte" : "__rl_Int";
			if (auto floatType = mlir::dyn_cast<FloatType>(type))
				return dataLayout.getTypeSize(converter.convertType(floatType)) == 4
									 ? "__rl_Float32"
									 : "__rl_Float";
			if (mlir::isa<BoolType>(type))
				return "__rl_Bool";
			if (typeNames.count(type))
				return typeNames[type] + "._desc";
			if (auto found = descriptors.find(type); found != descriptors.end())
				return found->second;

			// the descriptors a descriptor uses are defined before it
			if (auto array = mlir::dyn_cast<ArrayType>(type))
				descriptorOf(array.getUnderlying());
			if (auto reference = mlir::dyn_cast<ReferenceType>(type))
				descriptorOf(reference.getUnderlying());
			std::string name = "__rl_T" + std::to_string(descriptors.size());
			descriptors[type] = name;
			return name;
		}

		std::string descriptorDefinition(mlir::Type type)
		{
			if (mlir::isa<StringLiteralType>(type))
				return "__rl_stringLiteral(" + std::to_string(pointerSize) + ")";
			if (mlir::isa<OwningPtrType>(type))
				return "__rl_pointer(" + std::to_string(pointerSize) + ")";
			if (auto casted = mlir::dyn_cast<ReferenceType>(type))
				return "__rl_reference(" + descriptorOf(casted.getUnderlying()) + ", " +
							 std::to_string(pointerSize) + ")";
			auto array = mlir::cast<ArrayType>(type);
			auto length = mlir::cast<IntegerLiteralType>(array.getSize()).getValue();
			return "__rl_array(" + descriptorOf(array.getUnderlying()) + ", " +
						 std::to_string(length) + ", " +
						 std::to_string(strideOf(array.getUnderlying())) + ")";
		}

		void emitOverloadTable(
				llvm::StringRef variable,
				llvm::ArrayRef<Overload> overloads)
		{
			os << "const " << variable << " = [\n";
			for (const auto& overload : overloads)
			{
				os << "  { symbol: " << jsString(overload.symbol) << ", can: "
					 << (overload.canSymbol.empty() ? "null" : jsString(overload.canSymbol))
					 << ", params: [";
				for (auto param : overload.params)
					os << descriptorOf(param) << ", ";
				os << "], result: ";
				if (overload.result == nullptr)
					os << "null";
				else
					os << descriptorOf(overload.result);
				if (overload.trivialCopy)
					os << ", local: " << trivialCopyFunction(overload.copyType);
				os << " },\n";
			}
			os << "];\n";
		}

		// the copy that replaces a trivial assignment: the whole value, or the
		// payload of a member of an alternative and its tag
		std::string trivialCopyFunction(mlir::FunctionType type)
		{
			auto destination = stripped(type.getInput(0));
			auto source = stripped(type.getInput(1));
			auto index = trivialCopyMemberIndex(type);
			std::string out;
			llvm::raw_string_ostream s(out);
			s << "(destination, source) => { __rl_copy(destination, source, "
				<< layoutOf(source).size << ");";
			if (index)
				s << " __rl_mem().setBigInt64(destination + "
					<< layoutOf(destination).offsets[2] << ", " << *index << "n, true);";
			s << " }";
			return out;
		}

		void emitFieldAccessors(ClassType type)
		{
			const auto& layout = layoutOf(type);
			for (auto [index, member] : llvm::enumerate(type.getMembers()))
			{
				if (member.getName().starts_with("_"))
					continue;
				if (not isSupported(member.getType()))
					continue;
				auto name = fieldName(type, index);
				auto desc = descriptorOf(member.getType());
				auto offset = layout.offsets[index];
				os << "  get " << name << "() { return " << desc << ".get(this, "
					 << offset << "); }\n";
				if (not mlir::isa<OwningPtrType>(stripped(member.getType())))
					os << "  set " << name << "(value) { " << desc
						 << ".set(this, " << offset << ", value); }\n";
			}
		}

		void emitMethods(mlir::Type type)
		{
			auto found = methods.find(type);
			if (found == methods.end())
				return;
			for (auto& [name, overloads] : found->second)
				os << "  " << memberName(name, type) << "(...args) { return __rl_call("
					 << jsString(name) << ", " << methodTable(type, name)
					 << ", this, args); }\n";
		}

		std::string methodTable(mlir::Type type, llvm::StringRef name)
		{
			return "__rl_M_" + typeNames[type] + "_" + name.str();
		}

		void emitClass(mlir::Type type)
		{
			auto name = typeNames[type];
			if (auto casted = mlir::dyn_cast<ClassType>(type))
			{
				bool isEnum = enums.count(casted.getName()) != 0 and
											casted.getExplicitTemplateParameters().empty();
				os << "export class " << name << " extends "
					 << (isEnum ? "RLEnum" : "RLValue") << " {\n";
				emitFieldAccessors(casted);
				if (isEnum)
					for (auto [index, field] : llvm::enumerate(
									 enums[casted.getName()]
											 .getBody()
											 .getOps<EnumFieldDeclarationOp>()))
						os << "  static " << staticName(field.getName())
							 << "() { return this._make(" << index << "); }\n";
			}
			else
			{
				os << "export class " << name << " extends RLAlternative {\n";
			}
			emitMethods(type);
			os << "}\n";
		}

		void emitClassInfo(mlir::Type type)
		{
			auto name = typeNames[type];
			const auto& layout = layoutOf(type);
			auto* context = type.getContext();
			auto unary = mlir::FunctionType::get(context, { type }, {});
			auto binary = mlir::FunctionType::get(context, { type, type }, {});
			os << name << "._size = " << layout.size << ";\n";
			// the layout, as the C header names it, which tests compare with C
			auto alternativeType = mlir::dyn_cast<AlternativeType>(type);
			os << name << "._rlName = "
				 << jsString(
								alternativeType ? alternativeType.getMangledName()
																: mlir::cast<ClassType>(type).mangledName())
				 << ";\n";
			if (auto classType = mlir::dyn_cast<ClassType>(type))
			{
				os << name << "._fields = { ";
				for (auto [index, member] : llvm::enumerate(classType.getMembers()))
					os << jsString(member.getName()) << ": " << layout.offsets[index]
						 << ", ";
				os << "};\n";
			}
			os << name << "._init = "
				 << (table.isTriviallyInitializable(type)
								 ? "null"
								 : jsString(mangledName("init", true, unary)))
				 << ";\n";
			os << name << "._drop = "
				 << (table.isTriviallyDestructible(type)
								 ? "null"
								 : jsString(mangledName("drop", true, unary)))
				 << ";\n";
			std::string assign = "null";
			for (auto op : module.getOps<FunctionOp>())
				if (op.getIsMemberFunction() and table.isAssignFunction(type, op) and
						not isTrivialCopy(op))
					assign = jsString(op.getMangledName());
			os << name << "._assign = " << assign << ";\n";
			os << name << "._toString = " << toStringOf(type) << ";\n";
			bool isString = isStringClass(type) and not stringMaker.empty();
			os << name << "._fromJS = " << fromJSOf(type) << ";\n";
			os << name << "._toJS = " << (isString ? "__rl_readString" : "null")
				 << ";\n";
			os << name << "._desc = __rl_class(" << name << ");\n";

			if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
			{
				os << name << "._tagOffset = " << layout.offsets[2] << ";\n";
				os << name << "._members = [";
				for (auto member : alternative.getUnderlying())
					os << "{ kind: " << jsString(kindName(member)) << ", get desc() { return "
						 << descriptorOf(member) << "; } }, ";
				os << "];\n";
				os << name << "._fromJS = __rl_fromMember(" << name << ");\n";
			}

			auto classType = mlir::dyn_cast<ClassType>(type);
			if (classType and enums.count(classType.getName()) and
					classType.getExplicitTemplateParameters().empty())
			{
				os << name << "._names = [";
				for (auto field : enums[classType.getName()]
															.getBody()
															.getOps<EnumFieldDeclarationOp>())
					os << jsString(field.getName()) << ", ";
				os << "];\n";
			}

			if (classType and isStringClass(classType))
			{
				auto vector = classType.getMembers()[0].getType();
				const auto& vectorLayout = layoutOf(vector);
				os << name << "._dataOffset = " << layout.offsets[0] << ";\n";
				os << name << "._vectorDataOffset = " << vectorLayout.offsets[0] << ";\n";
				os << name << "._vectorSizeOffset = " << vectorLayout.offsets[1] << ";\n";
				os << name
					 << ".prototype.toString = function () { return "
							"__rl_readString(this._addr()); };\n";
			}

			if (classType and isVectorClass(classType))
			{
				auto element = mlir::cast<OwningPtrType>(classType.getMembers()[0].getType())
														.getUnderlying();
				os << name << "._dataOffset = " << layout.offsets[0] << ";\n";
				os << name << "._sizeOffset = " << layout.offsets[1] << ";\n";
				os << name << "._stride = " << strideOf(element) << ";\n";
				os << "__rl_object_defineElement(" << name << ", () => "
					 << descriptorOf(element) << ");\n";
				os << "__rl_vector(" << name << ");\n";
			}
		}

		// whether values of type can be passed as numbers, as an enum can be
		// passed as the name of a member: the class has a single Int field
		// named value
		std::optional<uint64_t> numberFieldOffset(mlir::Type type)
		{
			auto classType = mlir::dyn_cast<ClassType>(type);
			if (not classType or classType.getMembers().size() != 1)
				return std::nullopt;
			auto member = classType.getMembers()[0];
			auto integer = mlir::dyn_cast<IntegerType>(stripped(member.getType()));
			if (member.getName() != "value" or not integer or integer.getSize() != 64)
				return std::nullopt;
			return layoutOf(type).offsets[0];
		}

		bool isEnum(mlir::Type type)
		{
			auto classType = mlir::dyn_cast<ClassType>(type);
			return classType and enums.count(classType.getName()) and
						 classType.getExplicitTemplateParameters().empty();
		}

		// the bounds of a BInt<min, max>
		std::optional<std::pair<int64_t, int64_t>> boundsOf(mlir::Type type)
		{
			auto classType = mlir::dyn_cast<ClassType>(type);
			if (not classType or classType.getName() != "BInt")
				return std::nullopt;
			auto parameters = classType.getExplicitTemplateParameters();
			if (parameters.size() != 2)
				return std::nullopt;
			auto min = mlir::dyn_cast<IntegerLiteralType>(parameters[0]);
			auto max = mlir::dyn_cast<IntegerLiteralType>(parameters[1]);
			if (not min or not max)
				return std::nullopt;
			// BInt<min, max> holds the values from min to max - 1
			return std::make_pair(min.getValue(), max.getValue() - 1);
		}

		std::string fromJSOf(mlir::Type type)
		{
			if (isStringClass(type) and not stringMaker.empty())
				return "{ check: (value) => typeof value === \"string\", make: (text) => "
							 "__rl_makeString(" +
							 jsString(stringMaker) + ", text) }";
			auto offset = numberFieldOffset(type);
			if (not offset)
				return "null";
			auto name = typeNames[type];
			if (isEnum(type))
				return "__rl_fromName(" + name + ", " + std::to_string(*offset) + ")";
			auto bounds = boundsOf(type);
			return "__rl_fromNumber(" + name + ", " + std::to_string(*offset) + ", " +
						 (bounds ? std::to_string(bounds->first) : "null") + ", " +
						 (bounds ? std::to_string(bounds->second) : "null") + ")";
		}

		std::string toStringOf(mlir::Type type)
		{
			for (auto op : module.getOps<FunctionOp>())
			{
				auto fType = op.getFunctionType();
				if (op.getUnmangledName() == "to_string" and fType.getNumInputs() == 1 and
						fType.getInput(0) == type and fType.getNumResults() == 1 and
						isStringClass(fType.getResult(0)))
					return jsString(op.getMangledName());
			}
			return "null";
		}

		// the name of the type of a member of an alternative, as kind returns it
		std::string kindName(mlir::Type type)
		{
			type = stripped(type);
			if (auto integer = mlir::dyn_cast<IntegerType>(type))
				return integer.getSize() == 8 ? "Byte" : "Int";
			if (mlir::isa<FloatType>(type))
				return "Float";
			if (mlir::isa<BoolType>(type))
				return "Bool";
			if (mlir::isa<StringLiteralType>(type))
				return "StringLiteral";
			if (typeNames.count(type))
				return typeNames[type];
			if (auto array = mlir::dyn_cast<ArrayType>(type))
				return kindName(array.getUnderlying()) + "[" +
							 std::to_string(
									 mlir::cast<IntegerLiteralType>(array.getSize()).getValue()) +
							 "]";
			return "pointer";
		}

		// the text written on os since the last call
		std::string takeSection()
		{
			os.flush();
			std::string out = std::move(section);
			section.clear();
			return out;
		}

		void emitModule()
		{
			stringMaker = findStringMaker();

			for (auto type : valueTypes)
				emitClass(type);
			auto classes = takeSection();

			for (auto type : valueTypes)
				emitClassInfo(type);
			auto classInfo = takeSection();

			for (auto& [name, overloads] : functions)
			{
				emitOverloadTable("__rl_F_" + name, overloads);
				os << "export function " << name << "(...args) { return __rl_call("
					 << jsString(name) << ", __rl_F_" << name << ", null, args); }\n";
			}
			for (auto& [type, byName] : methods)
				for (auto& [name, overloads] : byName)
					emitOverloadTable(methodTable(type, name), overloads);
			auto calls = takeSection();

			for (auto& [name, type] : aliases)
				if (typeNames.count(stripped(type)) and typeNames[stripped(type)] != name)
					os << "export const " << name << " = " << typeNames[stripped(type)]
						 << ";\n";
			auto aliasSection = takeSection();

			// descriptors of arrays, pointers and references, defined after the
			// classes they refer to and before the calls that use them. Each one
			// was registered after the descriptors it uses.
			for (size_t index = 0; index != descriptors.size(); index++)
			{
				auto type = (descriptors.begin() + index)->first;
				auto name = (descriptors.begin() + index)->second;
				os << "const " << name << " = " << descriptorDefinition(type) << ";\n";
			}
			auto other = takeSection();

			output << runtimeSource;
			output << "\nconst __rl_pointerSize = " << pointerSize << ";\n";
			output << "function __rl_object_defineElement(type, element) {\n"
								"  __rl_Object.defineProperty(type, \"_element\", { get: element "
								"});\n}\n";
			output << "\n// ---- classes\n\n" << classes;
			output << "\n" << classInfo;
			output << "\n// ---- other types\n\n" << other;
			output << "\n// ---- functions\n\n" << calls;
			output << "\n// ---- aliases\n\n" << aliasSection;
		}

		// ---- TypeScript

		// the name of a field or of a method of type in JavaScript. Names that
		// would hide a member of the wrapper get a trailing underscore.
		std::string memberName(llvm::StringRef name, mlir::Type type)
		{
			bool clash = name.starts_with("_") or valueMembers.contains(name);
			if (auto classType = mlir::dyn_cast<ClassType>(type))
			{
				clash |= isVectorClass(classType) and vectorMembers.contains(name);
				clash |= isEnum(type) and enumMembers.contains(name);
			}
			if (mlir::isa<AlternativeType>(type))
				clash |= alternativeMembers.contains(name);
			return clash ? (name + "_").str() : name.str();
		}

		// the name of the field at index of type in JavaScript. A field named
		// as a method of its class, such as a frame variable named as the
		// action it forwards, gets a trailing underscore. Frames can hold
		// several variables with the same name, declared in different scopes:
		// the second is name_2, the third name_3.
		std::string fieldName(ClassType type, unsigned index)
		{
			auto members = type.getMembers();
			auto name = members[index].getName();
			unsigned previous = 0;
			for (unsigned i = 0; i != index; i++)
				if (members[i].getName() == name)
					previous++;
			std::string out = memberName(name, type);
			if (previous != 0)
				out += "_" + std::to_string(previous + 1);
			auto found = methods.find(type);
			while (found != methods.end() and
						 llvm::any_of(found->second, [&](const auto& entry) {
							 return memberName(entry.first, type) == out;
						 }))
				out += "_";
			return out;
		}

		// the name of a static member, an enum value, of a class
		std::string staticName(llvm::StringRef name)
		{
			if (name.starts_with("_") or staticMembers.contains(name))
				return (name + "_").str();
			return name.str();
		}

		// the TypeScript type of values of type, of those accepted when input is
		// true. Parameters also accept a Ref, which receives the value the
		// function leaves in the argument.
		std::string tsType(mlir::Type type, bool input, bool parameter = false)
		{
			type = stripped(type);
			if (mlir::isa<IntegerType, FloatType>(type))
			{
				auto integer = mlir::dyn_cast<IntegerType>(type);
				std::string out = input and integer and integer.getSize() == 64
															? "number | bigint"
															: "number";
				return parameter ? out + " | Ref<number>" : out;
			}
			if (mlir::isa<BoolType>(type))
				return parameter ? "boolean | Ref<boolean>" : "boolean";
			if (mlir::isa<StringLiteralType>(type))
				return "string";
			if (mlir::isa<OwningPtrType>(type))
				return "number";
			if (auto reference = mlir::dyn_cast<ReferenceType>(type))
				return tsType(reference.getUnderlying(), false);
			if (typeNames.count(type))
			{
				if (isStringClass(type) and not stringMaker.empty())
					return input ? typeNames[type] + " | string" : "string";
				if (input and isVectorClass(type) and methods.count(type) and
						methods[type].contains("append"))
				{
					auto element = mlir::cast<OwningPtrType>(
														 mlir::cast<ClassType>(type).getMembers()[0].getType())
														 .getUnderlying();
					return typeNames[type] + " | ReadonlyArray<" + tsType(element, true) +
								 ">";
				}
				if (input and numberFieldOffset(type))
				{
					if (not isEnum(type))
						return typeNames[type] + " | number | bigint";
					std::string out = typeNames[type] + " | number";
					auto classType = mlir::cast<ClassType>(type);
					for (auto field :
							 enums[classType.getName()].getBody().getOps<EnumFieldDeclarationOp>())
						out += " | " + jsString(field.getName());
					return out;
				}
				auto alternative = mlir::dyn_cast<AlternativeType>(type);
				if (input and alternative and methods.count(type) and
						methods[type].contains("assign"))
				{
					std::string out = typeNames[type];
					for (auto member : alternative.getUnderlying())
						out += " | " + tsType(member, true);
					return out;
				}
				return typeNames[type];
			}
			auto array = mlir::cast<ArrayType>(type);
			auto element = tsType(array.getUnderlying(), false);
			if (input)
				return "RLArray<" + element + "> | ReadonlyArray<" +
							 tsType(array.getUnderlying(), true) + ">";
			return "RLArray<" + element + ">";
		}

		std::string tsResult(const Overload& overload)
		{
			if (overload.result == nullptr)
				return "void";
			if (isStringClass(overload.result) and not stringMaker.empty())
				return "string";
			return tsType(overload.result, false);
		}

		void emitSignatures(
				llvm::StringRef prefix,
				llvm::StringRef name,
				llvm::ArrayRef<Overload> overloads)
		{
			// overloads that differ only in types JavaScript does not
			// distinguish, such as Byte and Float, are declared once
			llvm::StringSet<> declared;
			for (const auto& overload : overloads)
			{
				std::string signature;
				llvm::raw_string_ostream line(signature);
				line << prefix << name << "(";
				for (auto [index, param] : llvm::enumerate(overload.params))
				{
					if (index != 0)
						line << ", ";
					line << overload.paramNames[index] << ": "
							 << tsType(param, true, true);
				}
				line << "): " << tsResult(overload) << ";\n";
				if (declared.insert(signature).second)
					os << signature;
			}
		}

		void emitDeclarations()
		{
			stringMaker = findStringMaker();
			emitDeclarationText();
			output << takeSection();
		}

		void emitDeclarationText()
		{
			os << R"TS(// Generated by rlc. Do not edit.
/// <reference lib="esnext.disposable" />

/**
 * Passed where a function takes a number or a boolean, receives the value
 * the function leaves in that argument, such as a context argument of an
 * action.
 */
export interface Ref<T> {
  value: T;
}

/** Base class of the errors raised by the wrapper. */
export declare class RLError extends Error {}
/** Raised when a function or an action is called while its precondition does not hold. */
export declare class PreconditionError extends RLError {}
/** Raised when a value is used after it, or the value that contains it, was disposed. */
export declare class DisposedError extends RLError {}

/**
 * Instantiates the WebAssembly module. factory is the function exported by
 * the module emscripten generated with -sMODULARIZE, or the module itself.
 */
export declare function load(factory: ((options?: object) => Promise<object>) | Promise<object> | object, options?: object): Promise<object>;

/** A value of the program, stored in the memory of the WebAssembly module. */
export declare abstract class RLValue implements Disposable {
  /** True when the value owns its memory, false when it is a view into another value. */
  readonly owned: boolean;
  /** True when the value can no longer be used, because it or its owner was disposed. */
  readonly disposed: boolean;
  /** Destroys a value created from JavaScript. Disposing it again does nothing. */
  dispose(): void;
  /** A copy of the value that owns its memory. */
  clone(): this;
  toString(): string;
  [Symbol.dispose](): void;
}

/** The elements of an array of the program, a view into the value holding them. */
export declare class RLArray<T> implements Iterable<T> {
  private constructor();
  readonly length: number;
  /** The element at index. */
  at(index: number): T;
  /** Replaces the element at index with a copy of value. */
  set(index: number, value: T): void;
  [Symbol.iterator](): Iterator<T>;
  /** The elements as a JavaScript array. */
  toArray(): T[];
}

/** A value of an alternative type, which holds one of its members at a time. */
export declare abstract class RLAlternative<Members extends Record<string, unknown>> extends RLValue {
  /** The name of the type of the member the value holds. */
  readonly kind: keyof Members & string;
  /** True when the value holds a member of the type named kind. */
  is<K extends keyof Members & string>(kind: K): boolean;
  /** The member of the type named kind, or undefined if the value holds another member. */
  as<K extends keyof Members & string>(kind: K): Members[K] | undefined;
}

/** A value of an enum, whose value field is the index of one of its names. */
export declare abstract class RLEnum<Names extends string> extends RLValue {
  /** The name of the member of the enum the value holds. */
  name: Names;
  value: number;
}

)TS";
			for (auto type : valueTypes)
				emitClassDeclaration(type);

			for (auto& [name, overloads] : functions)
				emitSignatures("export declare function ", name, overloads);

			for (auto& [name, type] : aliases)
			{
				auto stripped = ::stripped(type);
				if (typeNames.count(stripped))
				{
					if (typeNames[stripped] == name)
						continue;
					os << "export type " << name << " = " << typeNames[stripped] << ";\n";
					os << "export declare const " << name << ": typeof "
						 << typeNames[stripped] << ";\n";
				}
				else
				{
					os << "export type " << name << " = " << tsType(type, false) << ";\n";
				}
			}
		}

		void emitClassDeclaration(mlir::Type type)
		{
			auto name = typeNames[type];
			auto classType = mlir::dyn_cast<ClassType>(type);
			bool isEnum = classType and enums.count(classType.getName()) and
										classType.getExplicitTemplateParameters().empty();

			os << "export declare class " << name << " extends ";
			if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
			{
				os << "RLAlternative<{ ";
				for (auto member : alternative.getUnderlying())
					os << jsString(kindName(member)) << ": " << tsType(member, false)
						 << "; ";
				os << "}>";
			}
			else if (isEnum)
			{
				os << "RLEnum<";
				bool first = true;
				for (auto field : enums[classType.getName()]
															.getBody()
															.getOps<EnumFieldDeclarationOp>())
				{
					if (not first)
						os << " | ";
					first = false;
					os << jsString(field.getName());
				}
				if (first)
					os << "never";
				os << ">";
			}
			else
			{
				os << "RLValue";
			}
			os << " {\n";
			os << "  constructor();\n";
			os << "  /** A new value holding a copy of value, converted if needed. */\n";
			os << "  static from(value: " << tsType(type, true) << "): " << name
				 << ";\n";

			if (classType)
			{
				for (auto [index, member] : llvm::enumerate(classType.getMembers()))
				{
					if (member.getName().starts_with("_") or
							not isSupported(member.getType()))
						continue;
					if (isEnum and member.getName() == "value")
						continue;
					auto field = fieldName(classType, index);
					if (mlir::isa<OwningPtrType>(stripped(member.getType())))
					{
						os << "  readonly " << field << ": number;\n";
						continue;
					}
					os << "  get " << field << "(): " << tsType(member.getType(), false)
						 << ";\n";
					os << "  set " << field << "(value: " << tsType(member.getType(), true)
						 << ");\n";
				}
				if (isEnum)
					for (auto field : enums[classType.getName()]
																.getBody()
																.getOps<EnumFieldDeclarationOp>())
						os << "  static " << staticName(field.getName()) << "(): " << name
							 << ";\n";
				if (isVectorClass(classType))
				{
					auto element =
							mlir::cast<OwningPtrType>(classType.getMembers()[0].getType())
									.getUnderlying();
					auto elementType = tsType(element, false);
					os << "  readonly length: number;\n";
					os << "  at(index: number): " << elementType << ";\n";
					os << "  [Symbol.iterator](): Iterator<" << elementType << ">;\n";
					os << "  toArray(): " << elementType << "[];\n";
				}
			}

			if (auto found = methods.find(type); found != methods.end())
				for (auto& [method, overloads] : found->second)
					emitSignatures("  ", memberName(method, type), overloads);
			os << "}\n";
		}

		llvm::StringSet<> ownedNames;
	};
}	 // namespace

namespace mlir::rlc
{
	struct PrintJavaScriptPass
			: impl::PrintJavaScriptPassBase<PrintJavaScriptPass>
	{
		using impl::PrintJavaScriptPassBase<
				PrintJavaScriptPass>::PrintJavaScriptPassBase;

		void runOnOperation() override
		{
			JavaScriptEmitter emitter(getOperation(), *OS);
			if (mlir::failed(emitter.emit(declarations)))
				signalPassFailure();
		}
	};
}	 // namespace mlir::rlc
