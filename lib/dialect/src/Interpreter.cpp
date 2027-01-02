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

// Runs a whole program with the compile time evaluator, right after type
// checking, so the program is the one the formatter prints. Nothing has been
// lowered: the interpreter applies the implicit lifecycle rules of
// Lifecycle.hpp, destroys values where LifetimeAnalysis says they stop
// living, checks preconditions on each call and runs template functions
// with the substitution of their instance. Values follow the storage of the
// compiled program: every operation that produces storage, such as a
// construction or a constant, owns a slot, and accesses to fields, elements,
// alternatives and references bind their result to the slot they designate.

#include <cstdlib>
#include <cctype>
#include <cerrno>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/TypeSwitch.h"
#include "llvm/Support/thread.h"
#include "mlir/Pass/Pass.h"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/TemplateActions.hpp"

using namespace mlir::rlc;

// values

CtValue mlir::rlc::makeUninitialized(mlir::Type type)
{
	auto composite = [&](llvm::ArrayRef<mlir::Type> fields) {
		auto object = std::make_unique<CtComposite>();
		object->type = type;
		for (auto field : fields)
			object->fields.push_back(makeUninitialized(field));
		return CtValue::composite(std::move(object));
	};
	if (auto cls = mlir::dyn_cast<ClassType>(type))
	{
		llvm::SmallVector<mlir::Type, 4> fields;
		for (auto member : cls.getMembers())
			fields.push_back(member.getType());
		return composite(fields);
	}
	if (auto array = mlir::dyn_cast<ArrayType>(type))
	{
		llvm::SmallVector<mlir::Type, 4> fields(
				array.getArraySize(), array.getUnderlying());
		return composite(fields);
	}
	if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
		return composite(alternative.getUnderlying());
	return CtValue::uninitialized();
}

// the value held by a value template argument
static CtValue valueFromLiteral(mlir::Type type, mlir::Attribute value)
{
	if (auto alias = mlir::dyn_cast<AliasType>(type))
		return valueFromLiteral(alias.getUnderlying(), value);
	if (auto member = mlir::dyn_cast<EnumValueAttr>(value))
	{
		auto result = makeUninitialized(type);
		result.getComposite()->fields.front() =
				CtValue::integer(member.getIndex(), 64);
		return result;
	}
	auto elements = mlir::dyn_cast<mlir::ArrayAttr>(value);
	if (not elements)
		return CtValue(value);

	auto result = makeUninitialized(type);
	auto* composite = result.getComposite();
	if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
	{
		auto index = mlir::cast<mlir::IntegerAttr>(elements[0]).getInt();
		composite->active = index;
		composite->fields[index] =
				valueFromLiteral(alternative.getUnderlying()[index], elements[1]);
		return result;
	}
	if (auto array = mlir::dyn_cast<ArrayType>(type))
	{
		for (auto [field, element] : llvm::zip(composite->fields, elements))
			field = valueFromLiteral(array.getUnderlying(), element);
		return result;
	}
	auto cls = mlir::cast<ClassType>(type);
	for (auto [field, member, element] :
			 llvm::zip(composite->fields, cls.getMembers(), elements))
		field = valueFromLiteral(member.getType(), element);
	return result;
}

mlir::FailureOr<CtValue> mlir::rlc::makeZero(
		mlir::Type type, mlir::Location location)
{
	if (auto integer = mlir::dyn_cast<IntegerType>(type))
		return CtValue::integer(0, integer.getSize());
	if (mlir::isa<BoolType>(type))
		return CtValue::boolean(false);
	if (mlir::isa<FloatType>(type))
		return CtValue::real(0);
	if (mlir::isa<OwningPtrType>(type))
		return CtValue::pointer(nullptr);
	if (mlir::isa<StringLiteralType>(type))
		return CtValue(mlir::StringAttr::get(type.getContext(), ""));
	if (mlir::isa<mlir::FunctionType>(type))
		return CtValue::function(nullptr);

	auto value = makeUninitialized(type);
	auto* composite = value.getComposite();
	if (composite == nullptr)
		return mlir::emitError(location) << "values of type " << prettyType(type)
																		 << " cannot be created by the interpreter";
	llvm::SmallVector<mlir::Type, 4> fields;
	if (auto cls = mlir::dyn_cast<ClassType>(type))
		for (auto member : cls.getMembers())
			fields.push_back(member.getType());
	else if (auto array = mlir::dyn_cast<ArrayType>(type))
		fields.assign(array.getArraySize(), array.getUnderlying());
	else
		fields.append(
				mlir::cast<AlternativeType>(type).getUnderlying().begin(),
				mlir::cast<AlternativeType>(type).getUnderlying().end());
	for (auto [field, fieldType] : llvm::zip(composite->fields, fields))
	{
		auto zero = makeZero(fieldType, location);
		if (mlir::failed(zero))
			return mlir::failure();
		field = std::move(*zero);
	}
	return value;
}

// The value of a constant or a global, whose content is written as an
// attribute.
static mlir::FailureOr<CtValue> fromAttribute(
		mlir::Attribute attribute, mlir::Type type, mlir::Location location)
{
	if (auto array = mlir::dyn_cast<ArrayType>(type))
	{
		auto elements = mlir::dyn_cast<mlir::ArrayAttr>(attribute);
		if (not elements or
				static_cast<int64_t>(elements.size()) != array.getArraySize())
			return mlir::emitError(location)
						 << "internal error: the content of a constant array does not "
								"match its type";
		auto object = std::make_unique<CtComposite>();
		object->type = type;
		for (auto element : elements)
		{
			auto value = fromAttribute(element, array.getUnderlying(), location);
			if (mlir::failed(value))
				return mlir::failure();
			object->fields.push_back(std::move(*value));
		}
		return CtValue::composite(std::move(object));
	}
	CtValue value(attribute);
	if (auto integer = mlir::dyn_cast<IntegerType>(type);
			integer and value.getKind() == CtValue::Kind::integer)
		return CtValue::integer(value.getInt(), integer.getSize());
	if (mlir::isa<BoolType>(type) and value.getKind() == CtValue::Kind::integer)
		return CtValue::boolean(value.getInt() != 0);
	if (value.getKind() == CtValue::Kind::attribute and
			not mlir::isa<mlir::StringAttr>(value.getAttribute()))
		return mlir::emitError(location)
					 << "internal error: unsupported constant of type "
					 << prettyType(type);
	return value;
}

static mlir::FunctionType functionTypeOf(mlir::Operation* fun)
{
	if (auto compileTime = mlir::dyn_cast<CompileTimeFunctionOp>(fun))
		return compileTime.getFunctionType();
	if (auto action = mlir::dyn_cast<ActionFunction>(fun))
		return action.getMainActionType();
	return mlir::cast<FunctionOp>(fun).getFunctionType();
}

// functions defined at module level and globals

CtValue* mlir::rlc::interpretModuleValue(
		mlir::Value value, CompileTimeEvaluator& evaluator)
{
	auto* op = value.getDefiningOp();
	if (op == nullptr or not mlir::isa<mlir::ModuleOp>(op->getParentOp()))
		return nullptr;
	if (mlir::isa<FunctionOp>(op))
		return evaluator.newSlot(CtValue::function(op));
	// the functions an action function defines: the function starting it,
	// is_done and one per distinct action statement
	if (auto action = mlir::dyn_cast<ActionFunction>(op))
	{
		auto index = mlir::cast<mlir::OpResult>(value).getResultNumber();
		int64_t member = index == 0		? CtValue::actionStart
										 : index == 1 ? CtValue::actionIsDone
																	: static_cast<int64_t>(index) - 2;
		return evaluator.newSlot(CtValue::actionMember(action, member));
	}

	auto global = mlir::dyn_cast<ConstantGlobalOp>(op);
	if (not global)
		return nullptr;
	bool created = false;
	auto* slot = evaluator.getSession().getGlobal(op, created);
	if (not created)
	{
		if (slot->isAssigned())
			return slot;
		mlir::emitError(evaluator.currentLocation())
				<< "global " << global.getName()
				<< " is read while it is being initialized";
		return nullptr;
	}

	auto type = global.getResult().getType();
	auto initializer =
			mlir::dyn_cast<mlir::FlatSymbolRefAttr>(global.getValues());
	if (initializer == nullptr)
	{
		auto content = fromAttribute(global.getValues(), type, global.getLoc());
		if (mlir::failed(content))
			return nullptr;
		*slot = std::move(*content);
		return slot;
	}

	// const NAME = function(): the global is the result of the function
	auto module = evaluator.getModule();
	for (auto fun : module.getOps<FunctionOp>())
	{
		auto funType = fun.getFunctionType();
		if (fun.getUnmangledName() != initializer.getValue() or
				fun.getIsMemberFunction() or funType.getNumInputs() != 0 or
				funType.getNumResults() != 1 or funType.getResult(0) != type)
			continue;
		auto result = callFunction(module, fun, {}, global.getLoc());
		if (mlir::failed(result))
			return nullptr;
		*slot = std::move(*result);
		return slot;
	}
	// const NAME = action(): the global is the frame the action returns
	for (auto action : module.getOps<ActionFunction>())
	{
		auto actionType = action.getMainActionType();
		if (action.getUnmangledName() != initializer.getValue() or
				actionType.getNumInputs() != 0 or action.getClassType() != type)
			continue;
		auto result = callActionMember(
				module,
				CtValue::actionMember(action, CtValue::actionStart),
				{},
				global.getLoc());
		if (mlir::failed(result))
			return nullptr;
		*slot = std::move(*result);
		return slot;
	}
	mlir::emitError(global.getLoc())
			<< "could not find the function " << initializer.getValue()
			<< " used to initialize " << global.getName();
	return nullptr;
}

// functions provided by the runtime library

namespace
{
	CtComposite* fieldNamed(CtValue& value, llvm::StringRef name)
	{
		auto* composite = value.getComposite();
		if (composite == nullptr)
			return nullptr;
		auto cls = mlir::dyn_cast<ClassType>(composite->type);
		if (not cls)
			return nullptr;
		for (auto [member, field] : llvm::zip(cls.getMembers(), composite->fields))
			if (member.getName() == name)
				return field.getComposite();
		return nullptr;
	}

	CtValue* scalarNamed(CtComposite* composite, llvm::StringRef name)
	{
		auto cls = mlir::dyn_cast<ClassType>(composite->type);
		if (not cls)
			return nullptr;
		for (auto [member, field] : llvm::zip(cls.getMembers(), composite->fields))
			if (member.getName() == name)
				return &field;
		return nullptr;
	}

	// The parts of a String of the standard library: a vector of bytes whose
	// size counts the terminator.
	struct StringParts
	{
		CtHeapBlock* data;
		CtValue* size;
		CtValue* capacity;
	};

	mlir::FailureOr<StringParts> stringParts(
			CtValue& string, mlir::Location location)
	{
		auto* vector = fieldNamed(string, "_data");
		CtValue* data = vector ? scalarNamed(vector, "_data") : nullptr;
		CtValue* size = vector ? scalarNamed(vector, "_size") : nullptr;
		CtValue* capacity = vector ? scalarNamed(vector, "_capacity") : nullptr;
		if (data == nullptr or size == nullptr or capacity == nullptr or
				data->getKind() != CtValue::Kind::pointer or
				data->getPointer() == nullptr or data->getPointer()->freed or
				size->getKind() != CtValue::Kind::integer)
		{
			mlir::emitError(location)
					<< "a string passed to a library function is not initialized";
			return mlir::failure();
		}
		return StringParts{ data->getPointer(), size, capacity };
	}

	// the characters of string up to its terminator, starting at start
	mlir::FailureOr<std::string> readString(
			CtValue& string, int64_t start, mlir::Location location)
	{
		auto parts = stringParts(string, location);
		if (mlir::failed(parts))
			return mlir::failure();
		std::string text;
		auto& elements = parts->data->elements;
		for (int64_t index = start;
				 index >= 0 and index < static_cast<int64_t>(elements.size());
				 index++)
		{
			const auto& element = elements[index];
			if (element.getKind() != CtValue::Kind::integer or element.getInt() == 0)
				break;
			text.push_back(static_cast<char>(element.getInt()));
		}
		return text;
	}

	mlir::LogicalResult appendToString(
			CtValue& string, llvm::StringRef text, mlir::Location location)
	{
		auto parts = stringParts(string, location);
		if (mlir::failed(parts))
			return mlir::failure();
		auto& elements = parts->data->elements;
		int64_t size = parts->size->getInt();
		int64_t newSize = size + static_cast<int64_t>(text.size());
		while (static_cast<int64_t>(elements.size()) < newSize)
			elements.push_back(CtValue::integer(0, 8));
		for (auto [index, character] : llvm::enumerate(text))
			elements[size - 1 + index] = CtValue::integer(character, 8);
		elements[newSize - 1] = CtValue::integer(0, 8);
		*parts->size = CtValue::integer(newSize, 64);
		*parts->capacity =
				CtValue::integer(static_cast<int64_t>(elements.size()), 64);
		return mlir::success();
	}

	// Reads a number from the string at index, as the runtime library does. read
	// moves its second argument after the number, and returns nothing if it is
	// out of the range of the type.
	mlir::FailureOr<CtValue> parseString(
			llvm::function_ref<std::optional<CtValue>(const char*, char**)> read,
			llvm::ArrayRef<CtValue*> arguments,
			mlir::Location location)
	{
		int64_t index = arguments[2]->getInt();
		auto text = readString(*arguments[1], index, location);
		if (mlir::failed(text))
			return mlir::failure();
		char* end = nullptr;
		auto result = read(text->c_str(), &end);
		if (not result.has_value() or end == text->c_str())
			return CtValue::boolean(false);
		*arguments[0] = *result;
		*arguments[2] = CtValue::integer(index + (end - text->c_str()), 64);
		return CtValue::boolean(true);
	}

	std::optional<CtValue> readInteger(const char* text, char** end, int bits)
	{
		errno = 0;
		long long value = std::strtoll(text, end, 10);
		if (errno == ERANGE or not llvm::isIntN(bits, value))
			return std::nullopt;
		return CtValue::integer(value, bits);
	}

	// The functions that a safe program can call. They only read and write the
	// values of the program and its output. A function that reaches anything
	// else, such as load_file, must stay out.
	bool isSafeNative(llvm::StringRef name)
	{
		constexpr llvm::StringLiteral names[] = {
			"error_at",			"print_string",		 "print_string_lit", "append_to_string",
			"parse_string", "is_alphanumeric", "sqrt"
		};
		return llvm::is_contained(names, name);
	}

	// Whether fun is declared as the runtime library defines it. Programs can
	// declare any function, and the values are read as the types say.
	bool hasRuntimeSignature(FunctionOp fun)
	{
		auto spell = [](mlir::Type type) -> char {
			if (auto integer = mlir::dyn_cast<IntegerType>(type))
				return integer.getSize() == 8 ? 'b' : 'i';
			if (mlir::isa<FloatType>(type))
				return 'f';
			if (mlir::isa<BoolType>(type))
				return 'B';
			if (mlir::isa<StringLiteralType>(type))
				return 'l';
			if (mlir::isa<VoidType>(type))
				return 'v';
			auto cls = mlir::dyn_cast<ClassType>(type);
			return cls and cls.getName() == "String" ? 's' : '?';
		};
		std::string signature = (fun.getUnmangledName() + " ").str();
		for (auto type : fun.getFunctionType().getInputs())
			signature += spell(type);
		auto results = fun.getFunctionType().getResults();
		signature += results.empty() ? 'v' : spell(results[0]);
		constexpr llvm::StringLiteral signatures[] = {
			"error_at llv",					"error_at lsv",					"print_string sv",
			"print_string_lit lv",	"append_to_string isv", "append_to_string bsv",
			"append_to_string fsv", "parse_string isiB",		"parse_string bsiB",
			"parse_string fsiB",		"is_alphanumeric bB",		"sqrt ff",
			"load_file ssB",				"read_line sB"
		};
		return llvm::is_contained(signatures, signature);
	}

	// whether file is one of those the program was read from
	bool isProgramFile(mlir::ModuleOp module, llvm::StringRef file)
	{
		return module
				.walk([&](mlir::Operation* op) {
					auto position = op->getLoc()->findInstanceOf<mlir::FileLineColLoc>();
					return position and position.getFilename().getValue() == file
										 ? mlir::WalkResult::interrupt()
										 : mlir::WalkResult::advance();
				})
				.wasInterrupted();
	}

	mlir::FailureOr<CtValue> callNative(
			FunctionOp fun,
			llvm::ArrayRef<CtValue*> arguments,
			mlir::Location location)
	{
		auto name = fun.getUnmangledName();
		auto inputs = fun.getFunctionType().getInputs();
		auto& session = CtSessionScope().get();
		auto module = fun->getParentOfType<mlir::ModuleOp>();
		bool safe = module->hasAttr(safeProgramAttrName);
		if (safe and not isSafeNative(name))
			return mlir::emitError(location)
						 << "function " << name << " cannot be called with --safe";
		if (not hasRuntimeSignature(fun))
			return mlir::emitError(location)
						 << "function " << name
						 << " has no body and is not provided by the interpreter";
		for (auto* argument : arguments)
			if (not argument->isInitialized())
				return mlir::emitError(location)
							 << "an argument of " << name << " is not initialized";

		auto isByte = [&](size_t index) {
			auto integer = mlir::dyn_cast<IntegerType>(inputs[index]);
			return integer and integer.getSize() == 8;
		};

		if (name == "error_at" and arguments.size() == 2 and
				mlir::isa<StringLiteralType>(inputs[0]))
		{
			auto source = mlir::cast<mlir::StringAttr>(arguments[0]->getAttribute());
			auto [prefix, columnText] = source.getValue().rsplit(':');
			auto [file, lineText] = prefix.rsplit(':');
			unsigned line, column;
			if (file.empty() or lineText.getAsInteger(10, line) or
					columnText.getAsInteger(10, column) or not line or not column)
				return mlir::emitError(location, "invalid source location");
			mlir::Location target =
					mlir::FileLineColLoc::get(fun.getContext(), file, line, column);
			// the line of an error is printed, which reads its file
			if (safe and not isProgramFile(module, file))
				target = location;
			if (mlir::isa<StringLiteralType>(inputs[1]))
				return mlir::emitError(target)
							 << mlir::cast<mlir::StringAttr>(arguments[1]->getAttribute()).getValue();
			auto message = readString(*arguments[1], 0, location);
			if (mlir::failed(message))
				return mlir::failure();
			return mlir::emitError(target, *message);
		}
		if (name == "print_string" and arguments.size() == 1)
		{
			auto text = readString(*arguments[0], 0, location);
			if (mlir::failed(text))
				return mlir::failure();
			session.getOutput() << *text << "\n";
			session.getOutput().flush();
			return CtValue();
		}
		if (name == "print_string_lit" and arguments.size() == 1)
		{
			auto text = mlir::cast<mlir::StringAttr>(arguments[0]->getAttribute());
			session.getOutput() << text.getValue() << "\n";
			session.getOutput().flush();
			return CtValue();
		}
		if (name == "append_to_string" and arguments.size() == 2)
		{
			char buffer[512];
			if (arguments[0]->getKind() == CtValue::Kind::real)
			{
				// as rl_append_to_string__double_String of the runtime does
				double real = arguments[0]->getReal();
				std::snprintf(buffer, sizeof(buffer), "%f", real);
				for (int digits = 6;
						 digits <= 17 and std::strtod(buffer, nullptr) != real;
						 digits++)
					std::snprintf(buffer, sizeof(buffer), "%.*g", digits, real);
			}
			else if (isByte(0))
				std::snprintf(
						buffer,
						sizeof(buffer),
						"%" PRId8,
						static_cast<int8_t>(arguments[0]->getInt()));
			else
				std::snprintf(
						buffer, sizeof(buffer), "%" PRId64, arguments[0]->getInt());
			if (mlir::failed(appendToString(*arguments[1], buffer, location)))
				return mlir::failure();
			return CtValue();
		}
		if (name == "parse_string" and arguments.size() == 3)
		{
			if (mlir::isa<FloatType>(inputs[0]))
				return parseString(
						[](const char* text, char** end) -> std::optional<CtValue> {
							return CtValue::real(std::strtod(text, end));
						},
						arguments,
						location);
			int bits = isByte(0) ? 8 : 64;
			return parseString(
					[bits](const char* text, char** end) {
						return readInteger(text, end, bits);
					},
					arguments,
					location);
		}
		if (name == "is_alphanumeric" and arguments.size() == 1)
		{
			auto character = arguments[0]->getInt();
			return CtValue::boolean(
					character >= 0 and (std::isalpha(static_cast<int>(character)) or
															std::isdigit(static_cast<int>(character))));
		}
		if (name == "sqrt" and arguments.size() == 1)
			return CtValue::real(std::sqrt(arguments[0]->getReal()));
		if (name == "load_file" and arguments.size() == 2)
		{
			auto fileName = readString(*arguments[0], 0, location);
			if (mlir::failed(fileName))
				return mlir::failure();
			std::ifstream file(*fileName);
			if (not file)
				return CtValue::boolean(false);
			std::stringstream content;
			content << file.rdbuf();
			auto parts = stringParts(*arguments[1], location);
			if (mlir::failed(parts))
				return mlir::failure();
			parts->data->elements[0] = CtValue::integer(0, 8);
			*parts->size = CtValue::integer(1, 64);
			if (mlir::failed(appendToString(*arguments[1], content.str(), location)))
				return mlir::failure();
			return CtValue::boolean(true);
		}
		if (name == "read_line" and arguments.size() == 1)
		{
			std::string line;
			const bool found = static_cast<bool>(std::getline(std::cin, line));
			if (not line.empty() and line.back() == '\r')
				line.pop_back();
			auto parts = stringParts(*arguments[0], location);
			if (mlir::failed(parts))
				return mlir::failure();
			parts->data->elements[0] = CtValue::integer(0, 8);
			*parts->size = CtValue::integer(1, 64);
			if (mlir::failed(appendToString(*arguments[0], line, location)))
				return mlir::failure();
			return CtValue::boolean(found);
		}
		return mlir::emitError(location)
					 << "function " << name
					 << " has no body and is not provided by the interpreter";
	}
}	 // namespace

mlir::LogicalResult mlir::rlc::reportAbort(
		mlir::Location location, llvm::StringRef message, CtSession& session)
{
	auto& output = session.getOutput();
	if (auto position = mlir::dyn_cast<mlir::FileLineColLoc>(location))
		output << position.getFilename().getValue() << ":" << position.getLine()
					 << ":" << position.getColumn() << " ";
	output << "error: " << message << "\n";
	output.flush();
	return mlir::emitError(location) << message;
}

mlir::FailureOr<CtValue> mlir::rlc::callFunction(
		mlir::ModuleOp module,
		mlir::Operation* fun,
		llvm::ArrayRef<CtValue*> arguments,
		mlir::Location callLocation,
		CtValue** returnedSlot,
		TemplateInstance instance)
{
	CtSessionScope scope;
	auto& session = scope.get();
	if (returnedSlot != nullptr)
		*returnedSlot = nullptr;

	if (static_cast<int64_t>(session.callStack.size()) >= session.maxCallDepth)
		return mlir::emitError(callLocation)
					 << "exceeded the maximum depth of " << session.maxCallDepth
					 << " nested calls";

	if (session.isInterpreting())
		if (auto result = callLibraryFunction(session, fun, arguments, returnedSlot))
			return std::move(*result);

	// errors raised while the call runs show the calls that led to them
	session.callStack.push_back({ fun, callLocation, instance });
	auto popFrame =
			llvm::make_scope_exit([&]() { session.callStack.pop_back(); });

	if (auto function = mlir::dyn_cast<FunctionOp>(fun);
			function and function.isDeclaration())
		return callNative(function, arguments, callLocation);

	CompileTimeEvaluator evaluator(module, fun, arguments, callLocation);
	if (instance)
		evaluator.setInstance(instance);
	auto respected = evaluator.runPrecondition();
	if (mlir::failed(respected))
		return mlir::failure();
	if (not *respected)
		return reportAbort(
				fun->getLoc(),
				("function " + mlir::cast<FunctionOp>(fun).getUnmangledName() +
				 " called without respecting precondition.")
						.str(),
				session);
	auto result = evaluator.run();
	if (returnedSlot != nullptr)
		*returnedSlot = evaluator.getReturnedSlot();
	return result;
}

// lifecycle of values in a type checked module

static mlir::Type withoutReference(mlir::Type type)
{
	if (auto reference = mlir::dyn_cast<ReferenceType>(type))
		return reference.getUnderlying();
	return type;
}

// the composite of slot, which becomes a value of type with uninitialized
// scalars if it was not one yet
static CtComposite* compositeOf(CtValue* slot, mlir::Type type)
{
	if (slot->getComposite() == nullptr or slot->getComposite()->type != type)
		*slot = makeUninitialized(type);
	return slot->getComposite();
}

static mlir::LogicalResult callLifecycleFunction(
		CompileTimeEvaluator& evaluator,
		CtSession::LifecycleFunction function,
		llvm::ArrayRef<CtValue*> arguments,
		mlir::Location location)
{
	return mlir::failure(
			mlir::failed(callFunction(
					evaluator.getModule(),
					function.function,
					arguments,
					location,
					nullptr,
					function.instance)));
}

mlir::LogicalResult mlir::rlc::initializeValue(
		CompileTimeEvaluator& evaluator,
		CtValue* slot,
		mlir::Type type,
		mlir::Location location)
{
	type = withoutReference(type);
	auto& session = evaluator.getSession();
	if (isZeroInitializedScalar(type))
	{
		auto zero = makeZero(type, location);
		if (mlir::failed(zero))
			return mlir::failure();
		*slot = std::move(*zero);
		return mlir::success();
	}
	if (auto init = session.lookUpLifecycleFunction(
					evaluator.getModule(), "init", { type }))
	{
		*slot = makeUninitialized(type);
		return callLifecycleFunction(evaluator, init, { slot }, location);
	}

	switch (implicitInitOf(type))
	{
		case ImplicitInit::zero:
		case ImplicitInit::none: {
			auto zero = makeZero(type, location);
			if (mlir::failed(zero))
				return mlir::failure();
			*slot = std::move(*zero);
			return mlir::success();
		}
		case ImplicitInit::members: {
			auto* composite = compositeOf(slot, type);
			for (auto [member, field] : llvm::zip(
							 mlir::cast<ClassType>(type).getMembers(), composite->fields))
				if (mlir::failed(
								initializeValue(evaluator, &field, member.getType(), location)))
					return mlir::failure();
			return mlir::success();
		}
		case ImplicitInit::elements: {
			auto* composite = compositeOf(slot, type);
			auto element = mlir::cast<ArrayType>(type).getUnderlying();
			for (auto& field : composite->fields)
				if (mlir::failed(initializeValue(evaluator, &field, element, location)))
					return mlir::failure();
			return mlir::success();
		}
		case ImplicitInit::firstMember: {
			auto* composite = compositeOf(slot, type);
			composite->active = 0;
			return initializeValue(
					evaluator,
					&composite->fields.front(),
					mlir::cast<AlternativeType>(type).getUnderlying().front(),
					location);
		}
	}
	llvm_unreachable("unknown kind of implicit init");
}

// makes member index of the alternative in target active, destroying the
// one that was, and initializes it
static mlir::LogicalResult activateMember(
		CompileTimeEvaluator& evaluator,
		CtValue* target,
		AlternativeType type,
		int64_t index,
		mlir::Location location)
{
	auto* composite = compositeOf(target, type);
	if (composite->active == index and composite->fields[index].isInitialized())
		return mlir::success();
	if (mlir::failed(destroyValue(evaluator, target, type, location)))
		return mlir::failure();
	composite = compositeOf(target, type);
	composite->active = index;
	return initializeValue(
			evaluator,
			&composite->fields[index],
			type.getUnderlying()[index],
			location);
}

mlir::LogicalResult mlir::rlc::assignValue(
		CompileTimeEvaluator& evaluator,
		CtValue* target,
		mlir::Type targetType,
		CtValue* source,
		mlir::Type sourceType,
		mlir::Location location)
{
	targetType = withoutReference(targetType);
	sourceType = withoutReference(sourceType);
	if (target == source)
		return mlir::success();
	auto& session = evaluator.getSession();
	auto module = evaluator.getModule();
	bool aggregate = mlir::isa<ClassType, ArrayType, AlternativeType>(targetType);
	if (not aggregate)
	{
		CtSession::assign(*target, *source);
		return mlir::success();
	}
	if (auto assign = session.lookUpLifecycleFunction(
					module, "assign", { targetType, sourceType }))
		return callLifecycleFunction(
				evaluator, assign, { target, source }, location);

	// the source may be part of the target
	CtValue copy = *source;
	auto* from = copy.getComposite();
	switch (implicitCopyOf(targetType, sourceType, session.getCopies(module)))
	{
		case ImplicitCopy::bytes:
			CtSession::assign(*target, copy);
			return mlir::success();
		case ImplicitCopy::elements:
		case ImplicitCopy::members: {
			if (from == nullptr)
			{
				CtSession::assign(*target, copy);
				return mlir::success();
			}
			auto* composite = compositeOf(target, targetType);
			llvm::SmallVector<mlir::Type, 4> types;
			if (auto cls = mlir::dyn_cast<ClassType>(targetType))
				for (auto member : cls.getMembers())
					types.push_back(member.getType());
			else
				types.assign(
						composite->fields.size(),
						mlir::cast<ArrayType>(targetType).getUnderlying());
			for (auto [field, sourceField, fieldType] :
					 llvm::zip(composite->fields, from->fields, types))
				if (mlir::failed(assignValue(
								evaluator,
								&field,
								fieldType,
								&sourceField,
								fieldType,
								location)))
					return mlir::failure();
			return mlir::success();
		}
		case ImplicitCopy::alternative: {
			if (from == nullptr or not copy.isInitialized())
			{
				CtSession::assign(*target, copy);
				return mlir::success();
			}
			auto type = mlir::cast<AlternativeType>(targetType);
			auto index = from->active;
			auto memberType = type.getUnderlying()[index];
			if (mlir::failed(
							activateMember(evaluator, target, type, index, location)))
				return mlir::failure();
			return assignValue(
					evaluator,
					&target->getComposite()->fields[index],
					memberType,
					&from->fields[index],
					memberType,
					location);
		}
		case ImplicitCopy::activateMember:
		case ImplicitCopy::activateMemberBytes: {
			auto type = mlir::cast<AlternativeType>(targetType);
			int64_t index = std::distance(
					type.getUnderlying().begin(),
					llvm::find(type.getUnderlying(), sourceType));
			if (mlir::failed(
							activateMember(evaluator, target, type, index, location)))
				return mlir::failure();
			return assignValue(
					evaluator,
					&target->getComposite()->fields[index],
					sourceType,
					&copy,
					sourceType,
					location);
		}
	}
	llvm_unreachable("unknown kind of implicit copy");
}

mlir::LogicalResult mlir::rlc::destroyValue(
		CompileTimeEvaluator& evaluator,
		CtValue* slot,
		mlir::Type type,
		mlir::Location location)
{
	type = withoutReference(type);
	auto& session = evaluator.getSession();
	auto module = evaluator.getModule();
	if (not slot->isInitialized())
		return mlir::success();
	if (not session.getDestructors().requiresDestructor(
					session.getBuilder(module).getSymbolTable(), type))
		return mlir::success();
	if (auto drop = session.lookUpLifecycleFunction(module, "drop", { type }))
		return callLifecycleFunction(evaluator, drop, { slot }, location);

	auto* composite = slot->getComposite();
	if (composite == nullptr)
		return mlir::success();
	if (auto cls = mlir::dyn_cast<ClassType>(type))
	{
		for (auto [member, field] : llvm::zip(cls.getMembers(), composite->fields))
			if (mlir::failed(
							destroyValue(evaluator, &field, member.getType(), location)))
				return mlir::failure();
		return mlir::success();
	}
	if (auto array = mlir::dyn_cast<ArrayType>(type))
	{
		for (auto& field : composite->fields)
			if (mlir::failed(
							destroyValue(evaluator, &field, array.getUnderlying(), location)))
				return mlir::failure();
		return mlir::success();
	}
	if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
		return destroyValue(
				evaluator,
				&composite->fields[composite->active],
				alternative.getUnderlying()[composite->active],
				location);
	return mlir::success();
}

static mlir::LogicalResult destroyAtEnd(
		CompileTimeEvaluator& evaluator, mlir::Value value, mlir::Location location)
{
	auto* slot = evaluator.lookUpSlot(value);
	if (slot == nullptr or not slot->isInitialized())
		return mlir::success();
	auto type = evaluator.instantiate(value.getType(), location);
	if (mlir::failed(type))
		return mlir::failure();
	return destroyValue(evaluator, slot, *type, location);
}

mlir::LogicalResult CompileTimeEvaluator::endLifetimes(mlir::Operation* point)
{
	auto& ends = getSession().getLifetimeEnds(module, fun);
	auto found = ends.find(point);
	if (found == ends.end())
		return mlir::success();
	// the operation reading the yielded values destroys the others after it
	if (point->getNumOperands() != 0)
	{
		for (auto value : found->second)
			pendingEnds.emplace_back(point->getParentOp(), value);
		return mlir::success();
	}
	for (auto value : found->second)
		if (mlir::failed(destroyAtEnd(*this, value, point->getLoc())))
			return mlir::failure();
	return mlir::success();
}

mlir::LogicalResult CompileTimeEvaluator::flushLifetimeEnds(
		mlir::Operation* reader)
{
	llvm::SmallVector<mlir::Value, 2> values;
	llvm::erase_if(pendingEnds, [&](auto& pending) {
		if (pending.first != reader)
			return false;
		values.push_back(pending.second);
		return true;
	});
	for (auto value : values)
		if (mlir::failed(destroyAtEnd(*this, value, reader->getLoc())))
			return mlir::failure();
	return mlir::success();
}

// operations

namespace
{
	using Evaluator = CompileTimeEvaluator;

	// the type of value in the current call, where the template parameters
	// of a template function stand for the types of its instance
	mlir::Type typeOf(Evaluator& evaluator, mlir::Value value)
	{
		auto type = value.getType();
		auto instantiated =
				evaluator.instantiate(type, evaluator.currentLocation());
		return mlir::succeeded(instantiated) ? *instantiated : type;
	}

	mlir::FailureOr<int64_t> getInteger(Evaluator& evaluator, mlir::Value value)
	{
		auto slot = evaluator.getInitialized(value);
		if (mlir::failed(slot))
			return mlir::failure();
		if ((*slot)->getKind() != CtValue::Kind::integer)
			return mlir::emitError(evaluator.currentLocation())
						 << "internal error: expected an integer";
		return (*slot)->getInt();
	}

	mlir::LogicalResult interpretCall(CallOp op, Evaluator& evaluator)
	{
		auto callee = evaluator.getInitialized(op.getCallee());
		if (mlir::failed(callee))
			return mlir::failure();
		// the precondition of a function without precondition is true
		if ((*callee)->getKind() == CtValue::Kind::boolean)
		{
			if (op.getNumResults() != 0)
				evaluator.setValue(op.getResult(0), **callee);
			return mlir::success();
		}
		auto* fun = (*callee)->getFunction();
		if (fun == nullptr)
			return mlir::emitError(op.getLoc())
						 << "a function value that is not initialized is called";

		llvm::SmallVector<CtValue*, 4> arguments;
		for (auto argument : op.getArgs())
		{
			auto slot = evaluator.getSlot(argument);
			if (mlir::failed(slot))
				return mlir::failure();
			arguments.push_back(*slot);
		}

		if ((*callee)->isActionMember())
		{
			auto result = callActionMember(
					evaluator.getModule(), **callee, arguments, op.getLoc());
			if (mlir::failed(result))
				return mlir::failure();
			if (op.getNumResults() != 0)
				evaluator.setValue(op.getResult(0), std::move(*result));
			return mlir::success();
		}

		// can f(args) evaluates the precondition of f
		if ((*callee)->isPrecondition())
		{
			CompileTimeEvaluator precondition(
					evaluator.getModule(), fun, arguments, op.getLoc());
			if (auto instance = (*callee)->getInstance())
				precondition.setInstance(instance);
			auto respected = precondition.runPrecondition();
			if (mlir::failed(respected))
				return mlir::failure();
			if (op.getNumResults() != 0)
				evaluator.setValue(op.getResult(0), CtValue::boolean(*respected));
			return mlir::success();
		}

		CtValue* returnedSlot = nullptr;
		auto result = callFunction(
				evaluator.getModule(),
				fun,
				arguments,
				op.getLoc(),
				&returnedSlot,
				(*callee)->getInstance());
		if (mlir::failed(result))
			return mlir::failure();
		if (op.getNumResults() == 0)
			return mlir::success();
		if (returnedSlot != nullptr)
			evaluator.bind(op.getResult(0), returnedSlot);
		else
			evaluator.setValue(op.getResult(0), std::move(*result));
		return mlir::success();
	}

	// the instance of a template function, or the function of the program a
	// function of a trait stands for, for the concrete types of the call
	mlir::LogicalResult interpretTemplateInstantiation(
			TemplateInstantiationOp op, Evaluator& evaluator)
	{
		auto instance = evaluator.instantiate(op.getType(), op.getLoc());
		if (mlir::failed(instance))
			return mlir::failure();
		auto signature = mlir::cast<mlir::FunctionType>(*instance);
		auto input = op.getInputTemplate();
		if (input.getDefiningOp()->hasAttr(actionTemplatePartAttr))
		{
			auto copy = resolveActionTemplatePart(
					mlir::cast<FunctionOp>(input.getDefiningOp()), signature);
			if (not copy)
			{
				emitMissingActionTemplateCopy(op.getLoc(), signature);
				return mlir::failure();
			}
			if (auto* slot = interpretModuleValue(copy, evaluator))
				evaluator.setValue(op.getResult(), CtValue(*slot));
			return mlir::success();
		}
		auto trait = input.getDefiningOp<TraitDefinition>();
		if (not trait)
		{
			auto generic = evaluator.getInitialized(input);
			if (mlir::failed(generic))
				return mlir::failure();
			auto* fun = (*generic)->getFunction();
			if (fun == nullptr)
				return mlir::emitError(op.getLoc())
							 << "internal error: instantiating a value that is not a "
									"function";
			TemplateInstance result{ signature, {} };
			for (auto type :
					 op.getTemplateArguments().getAsValueRange<mlir::TypeAttr>())
			{
				auto argument = evaluator.instantiate(type, op.getLoc());
				if (mlir::failed(argument))
					return mlir::failure();
				result.arguments.push_back(*argument);
			}
			evaluator.setValue(op.getResult(), CtValue::function(fun, result));
			return mlir::success();
		}

		auto index =
				llvm::find(trait.getResults(), input) - trait.getResults().begin();
		auto name = mlir::cast<mlir::StringAttr>(
										trait.getMetaType().getRequestedFunctionNames()[index])
										.getValue();
		auto& session = evaluator.getSession();
		auto resolver = OverloadResolver::forTrait(
				session.getBuilder(evaluator.getModule()).getSymbolTable());
		auto [overload, overloadSignature, templateArguments] =
				resolver.resolveInstance(
						op.getLoc(),
						resolver.isTraitFunctionMember(
								op.getLoc(), name, signature.getInputs()),
						name,
						signature.getInputs());
		auto* fun = overload ? overload.getDefiningOp() : nullptr;
		// is_done, or one of the actions of a game
		if (fun != nullptr and mlir::isa<ActionFunction>(fun))
			if (auto* slot = interpretModuleValue(overload, evaluator))
			{
				evaluator.setValue(op.getResult(), CtValue(*slot));
				return mlir::success();
			}
		if (fun == nullptr or not mlir::isa<FunctionOp>(fun))
			return mlir::emitError(op.getLoc())
						 << "could not find the function " << name << " for "
						 << prettyType(signature);
		TemplateInstance overloadInstance;
		if (resolver.isTemplateFunction(overload))
			overloadInstance = { overloadSignature, templateArguments };
		evaluator.setValue(
				op.getResult(), CtValue::function(fun, overloadInstance));
		return mlir::success();
	}

	// runs the body once for each field of a class or member of an
	// alternative, with its variables standing for that field of each
	// iterated value, as the compiled code does once the loop is unrolled
	mlir::LogicalResult interpretForField(
			ForFieldStatement op, Evaluator& evaluator)
	{
		auto expressions = evaluator.runExpressions(op.getCondition());
		if (mlir::failed(expressions))
			return mlir::failure();
		llvm::SmallVector<CtValue*, 2> iterated;
		for (auto expression : *expressions)
		{
			auto slot = evaluator.getSlot(expression);
			if (mlir::failed(slot))
				return mlir::failure();
			iterated.push_back(*slot);
		}
		auto type = typeOf(evaluator, expressions->front());
		llvm::SmallVector<std::pair<std::string, mlir::Type>, 4> fields;
		if (auto cls = mlir::dyn_cast<ClassType>(type))
			for (auto member : cls.getMembers())
				fields.emplace_back(member.getName().str(), member.getType());
		else if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
			for (auto member : alternative.getUnderlying())
				fields.emplace_back(prettyType(member), member);
		// Validate all values before indexing their storage, including when
		// the first class is empty or the types depend on template arguments.
		llvm::SmallVector<ClassType> classes;
		for (auto expression : *expressions)
		{
			auto other = typeOf(evaluator, expression);
			auto cls = mlir::dyn_cast<ClassType>(other);
			if (type != other && (!mlir::isa<ClassType>(type) || !cls ||
					cls.getMembers().size() != fields.size()))
				return mlir::emitError(op.getLoc(), "parallel field iteration requires classes with equal field counts");
			classes.push_back(cls);
		}
		if (fields.empty())
			return mlir::success();

		auto arguments = op.getNonFieldNameArgs();
		auto saved = evaluator.getSubstitutions();
		auto restore =
				llvm::make_scope_exit([&]() { evaluator.getSubstitutions() = saved; });
		for (auto [index, field] : llvm::enumerate(fields))
		{
			evaluator.getSubstitutions() = saved;
			// each variable has a type of its own that stands for the field
			for (auto [argument, cls] : llvm::zip(arguments, classes))
				evaluator.getSubstitutions().add(argument.getType(),
						cls ? cls.getMembers()[index].getType() : field.second);
			if (op.hasFieldNameVariable())
				evaluator.setValue(
						op.getBody().getArgument(0),
						CtValue(mlir::StringAttr::get(op.getContext(), field.first)));
			for (auto [argument, value] : llvm::zip(arguments, iterated))
			{
				auto* composite = value->getComposite();
				if (composite == nullptr)
					return mlir::emitError(op.getLoc())
								 << "this value is used before it is initialized";
				evaluator.bind(argument, &composite->fields[index]);
			}
			if (mlir::failed(evaluator.runRegion(op.getBody())))
				return mlir::failure();
			// break and continue act on the enclosing loop, as in the
			// unrolled code
			if (evaluator.hasReturned())
				return mlir::success();
		}
		return mlir::success();
	}

	mlir::LogicalResult interpretReturn(ReturnStatement op, Evaluator& evaluator)
	{
		auto& body = op.getBody();
		if (body.empty() or body.front().empty() or
				body.front().back().getNumOperands() == 0)
		{
			if (mlir::failed(evaluator.runRegion(body)))
				return mlir::failure();
			evaluator.setReturned(CtValue());
			return mlir::success();
		}
		auto value = evaluator.runExpression(body);
		if (mlir::failed(value))
			return mlir::failure();
		auto slot = evaluator.getSlot(*value);
		if (mlir::failed(slot))
			return mlir::failure();
		auto type = functionTypeOf(evaluator.getFunction());
		if (type.getNumResults() != 0 and
				mlir::isa<ReferenceType>(type.getResult(0)))
			evaluator.setReturnedSlot(*slot);
		else
			evaluator.setReturned(**slot);
		return mlir::success();
	}

	mlir::LogicalResult interpretArrayAccess(ArrayAccess op, Evaluator& evaluator)
	{
		auto container = evaluator.getAssigned(op.getValue());
		if (mlir::failed(container))
			return mlir::failure();
		auto index = getInteger(evaluator, op.getMemberIndex());
		if (mlir::failed(index))
			return mlir::failure();
		CtValue& value = **container;

		auto outOfBounds = [&](llvm::StringRef what, size_t size) {
			return mlir::emitError(op.getLoc())
						 << "index " << *index << " is out of bounds of " << what << " of "
						 << size << " elements";
		};

		if (auto* composite = value.getComposite())
		{
			if (*index < 0 or
					*index >= static_cast<int64_t>(composite->fields.size()))
				return outOfBounds("an array", composite->fields.size());
			evaluator.bind(op.getResult(), &composite->fields[*index]);
			return mlir::success();
		}
		if (value.getKind() == CtValue::Kind::pointer)
		{
			auto* block = value.getPointer();
			if (block == nullptr)
				return mlir::emitError(op.getLoc()) << "null pointer accessed";
			if (block->freed)
				return mlir::emitError(op.getLoc())
							 << "memory accessed after it was freed";
			if (*index < 0 or *index >= static_cast<int64_t>(block->elements.size()))
				return outOfBounds("a memory block", block->elements.size());
			evaluator.bind(op.getResult(), &block->elements[*index]);
			return mlir::success();
		}
		if (auto string =
						mlir::dyn_cast_or_null<mlir::StringAttr>(value.getAttribute()))
		{
			// the terminator of a string literal can be read
			auto text = string.getValue();
			if (*index < 0 or *index > static_cast<int64_t>(text.size()))
				return outOfBounds("a string literal", text.size() + 1);
			char character =
					*index == static_cast<int64_t>(text.size()) ? '\0' : text[*index];
			evaluator.setValue(op.getResult(), CtValue::integer(character, 8));
			return mlir::success();
		}
		if (auto list =
						mlir::dyn_cast_or_null<mlir::ArrayAttr>(value.getAttribute()))
		{
			if (*index < 0 or *index >= static_cast<int64_t>(list.size()))
				return outOfBounds("a list", list.size());
			evaluator.setValue(op.getResult(), CtValue(list[*index]));
			return mlir::success();
		}
		return mlir::emitError(op.getLoc())
					 << "this value is used before it is initialized";
	}

	// the index of the member of type that is the type member, or -1
	int64_t alternativeIndex(mlir::Type type, mlir::Type member)
	{
		auto alternative = mlir::dyn_cast<AlternativeType>(type);
		if (not alternative)
			return -1;
		const auto* found = llvm::find(alternative.getUnderlying(), member);
		if (found == alternative.getUnderlying().end())
			return -1;
		return std::distance(alternative.getUnderlying().begin(), found);
	}

	mlir::LogicalResult interpretUpcast(ValueUpcastOp op, Evaluator& evaluator)
	{
		auto slot = evaluator.getSlot(op.getInput());
		if (mlir::failed(slot))
			return mlir::failure();
		if (typeOf(evaluator, op.getInput()) == typeOf(evaluator, op.getResult()))
		{
			evaluator.bind(op.getResult(), *slot);
			return mlir::success();
		}
		auto index = alternativeIndex(
				typeOf(evaluator, op.getInput()), typeOf(evaluator, op.getResult()));
		auto* composite = (*slot)->getComposite();
		if (index < 0 or composite == nullptr)
			return mlir::emitError(op.getLoc())
						 << "internal error: cannot interpret the conversion of "
						 << prettyType(typeOf(evaluator, op.getInput())) << " to "
						 << prettyType(typeOf(evaluator, op.getResult()));
		evaluator.bind(op.getResult(), &composite->fields[index]);
		return mlir::success();
	}

	mlir::LogicalResult interpretIs(IsOp op, Evaluator& evaluator)
	{
		auto type = typeOf(evaluator, op.getExpression());
		auto target = evaluator.instantiate(op.getTypeOrTrait(), op.getLoc());
		if (mlir::failed(target))
			return mlir::failure();
		if (auto trait = mlir::dyn_cast<TraitMetaType>(*target))
		{
			auto& session = evaluator.getSession();
			std::pair<mlir::Type, mlir::Type> key(trait, type);
			auto known = session.respectedTraits.find(key);
			if (known == session.respectedTraits.end())
			{
				auto& table =
						session.getBuilder(evaluator.getModule()).getSymbolTable();
				bool respects =
						trait.typeRespectsTrait(op.getLoc(), type, table).succeeded();
				known = session.respectedTraits.try_emplace(key, respects).first;
			}
			evaluator.setValue(op.getResult(), CtValue::boolean(known->second));
			return mlir::success();
		}
		if (not mlir::isa<AlternativeType>(type))
		{
			evaluator.setValue(op.getResult(), CtValue::boolean(type == *target));
			return mlir::success();
		}
		auto slot = evaluator.getAssigned(op.getExpression());
		if (mlir::failed(slot))
			return mlir::failure();
		auto* composite = (*slot)->getComposite();
		if (composite == nullptr)
			return mlir::emitError(op.getLoc())
						 << "this value is used before it is initialized";
		auto index = alternativeIndex(type, *target);
		evaluator.setValue(
				op.getResult(), CtValue::boolean(composite->active == index));
		return mlir::success();
	}

	mlir::LogicalResult interpretCast(CastOp op, Evaluator& evaluator)
	{
		auto slot = evaluator.getInitialized(op.getLhs());
		if (mlir::failed(slot))
			return mlir::failure();
		const CtValue& input = **slot;
		auto type = typeOf(evaluator, op.getResult());
		using Kind = CtValue::Kind;
		auto asInteger = [&]() -> int64_t {
			if (input.getKind() == Kind::real)
				return static_cast<int64_t>(input.getReal());
			return input.getInt();
		};
		auto asReal = [&]() -> double {
			if (input.getKind() == Kind::real)
				return input.getReal();
			return static_cast<double>(input.getInt());
		};
		CtValue result;
		if (auto integer = mlir::dyn_cast<IntegerType>(type))
			result = CtValue::integer(asInteger(), integer.getSize());
		else if (mlir::isa<FloatType>(type))
			result = CtValue::real(asReal());
		else if (mlir::isa<BoolType>(type))
			result = CtValue::boolean(
					input.getKind() == Kind::real ? input.getReal() != 0
																				: input.getInt() != 0);
		else
			result = input;
		evaluator.setValue(op.getResult(), std::move(result));
		return mlir::success();
	}

	enum class Bitwise
	{
		bitAnd,
		bitOr,
		bitXor,
		leftShift,
		rightShift
	};

	mlir::LogicalResult interpretBitwise(
			mlir::Operation* op, Evaluator& evaluator, Bitwise kind)
	{
		auto lhsSlot = evaluator.getInitialized(op->getOperand(0));
		if (mlir::failed(lhsSlot))
			return mlir::failure();
		auto rhsSlot = evaluator.getInitialized(op->getOperand(1));
		if (mlir::failed(rhsSlot))
			return mlir::failure();
		const CtValue& lhs = **lhsSlot;
		const CtValue& rhs = **rhsSlot;
		if (lhs.getKind() != CtValue::Kind::integer or
				rhs.getKind() != CtValue::Kind::integer)
			return mlir::emitError(op->getLoc())
						 << "internal error: bitwise operation on values that are not "
								"integers";
		unsigned width = lhs.getWidth();
		uint64_t mask = width >= 64 ? ~uint64_t(0) : (uint64_t(1) << width) - 1;
		auto left = static_cast<uint64_t>(lhs.getInt());
		auto right = static_cast<uint64_t>(rhs.getInt());
		uint64_t result = 0;
		switch (kind)
		{
			case Bitwise::bitAnd:
				result = left & right;
				break;
			case Bitwise::bitOr:
				result = left | right;
				break;
			case Bitwise::bitXor:
				result = left ^ right;
				break;
			case Bitwise::leftShift:
				result = right >= width ? 0 : left << right;
				break;
			case Bitwise::rightShift:
				result = right >= width ? 0 : (left & mask) >> right;
				break;
		}
		evaluator.setValue(
				op->getResult(0),
				CtValue::integer(static_cast<int64_t>(result), width));
		return mlir::success();
	}

	unsigned byteSize(mlir::Type type)
	{
		if (auto integer = mlir::dyn_cast<IntegerType>(type))
			return integer.getSize() / 8;
		if (mlir::isa<FloatType>(type))
			return 8;
		return 1;
	}

	mlir::LogicalResult interpretAsByteArray(
			AsByteArrayOp op, Evaluator& evaluator)
	{
		auto slot = evaluator.getInitialized(op.getLhs());
		if (mlir::failed(slot))
			return mlir::failure();
		const CtValue& input = **slot;
		uint64_t bits = 0;
		if (input.getKind() == CtValue::Kind::real)
		{
			double real = input.getReal();
			std::memcpy(&bits, &real, sizeof(bits));
		}
		else
			bits = static_cast<uint64_t>(input.getInt());

		auto object = std::make_unique<CtComposite>();
		object->type = typeOf(evaluator, op.getResult());
		unsigned size = byteSize(typeOf(evaluator, op.getLhs()));
		for (unsigned index = 0; index != size; index++)
			object->fields.push_back(
					CtValue::integer(static_cast<int64_t>(bits >> (8 * index)), 8));
		evaluator.setValue(op.getResult(), CtValue::composite(std::move(object)));
		return mlir::success();
	}

	mlir::LogicalResult interpretFromByteArray(
			FromByteArrayOp op, Evaluator& evaluator)
	{
		auto slot = evaluator.getInitialized(op.getLhs());
		if (mlir::failed(slot))
			return mlir::failure();
		auto* bytes = (*slot)->getComposite();
		auto type = typeOf(evaluator, op.getResult());
		unsigned size = byteSize(type);
		if (bytes == nullptr or bytes->fields.size() < size)
			return mlir::emitError(op.getLoc())
						 << "internal error: not enough bytes to build a "
						 << prettyType(type);
		uint64_t bits = 0;
		for (unsigned index = 0; index != size; index++)
		{
			const auto& byte = bytes->fields[index];
			if (byte.getKind() != CtValue::Kind::integer)
				return mlir::emitError(op.getLoc())
							 << "this value is used before it is initialized";
			bits |= (static_cast<uint64_t>(byte.getInt()) & 0xFF) << (8 * index);
		}
		CtValue result;
		if (mlir::isa<FloatType>(type))
		{
			double real = 0;
			std::memcpy(&real, &bits, sizeof(real));
			result = CtValue::real(real);
		}
		else if (mlir::isa<BoolType>(type))
			result = CtValue::boolean(bits != 0);
		else
			result = CtValue::integer(static_cast<int64_t>(bits), byteSize(type) * 8);
		evaluator.setValue(op.getResult(), std::move(result));
		return mlir::success();
	}

	// Stops the program after a failed assertion, printing the message the
	// compiled program prints.
	mlir::LogicalResult abort(
			mlir::Location location, llvm::StringRef message, Evaluator& evaluator)
	{
		return reportAbort(location, message, evaluator.getSession());
	}

	mlir::LogicalResult interpretAssign(
			mlir::Value target, mlir::Value source, Evaluator& evaluator)
	{
		auto targetSlot = evaluator.getSlot(target);
		if (mlir::failed(targetSlot))
			return mlir::failure();
		auto sourceSlot = evaluator.getSlot(source);
		if (mlir::failed(sourceSlot))
			return mlir::failure();
		evaluator.assign(*targetSlot, **sourceSlot);
		return mlir::success();
	}
}	 // namespace

mlir::LogicalResult mlir::rlc::interpretOperation(
		mlir::Operation* op, CompileTimeEvaluator& evaluator)
{
	using Result = mlir::LogicalResult;
	return llvm::TypeSwitch<mlir::Operation*, Result>(op)
			.Case([&](CallOp op) { return interpretCall(op, evaluator); })
			.Case([&](ConstructOp op) -> Result {
				auto type = evaluator.instantiate(
						typeOf(evaluator, op.getResult()), op.getLoc());
				if (mlir::failed(type))
					return mlir::failure();
				if (lacksActionTemplateCopy(*type))
				{
					emitMissingActionTemplateCopy(
							op.getLoc(), mlir::cast<ClassType>(*type));
					return mlir::failure();
				}
				evaluator.setValue(op.getResult(), CtValue());
				return initializeValue(
						evaluator,
						evaluator.lookUpSlot(op.getResult()),
						*type,
						op.getLoc());
			})
			.Case([&](InplaceInitializeOp op) -> Result {
				auto slot = evaluator.getSlot(op.getValue());
				if (mlir::failed(slot))
					return mlir::failure();
				auto type = evaluator.instantiate(
						typeOf(evaluator, op.getValue()), op.getLoc());
				if (mlir::failed(type))
					return mlir::failure();
				return initializeValue(evaluator, *slot, *type, op.getLoc());
			})
			.Case([&](ImplicitAssignOp op) -> Result {
				auto target = evaluator.getSlot(op.getLhs());
				if (mlir::failed(target))
					return mlir::failure();
				auto source = evaluator.getSlot(op.getRhs());
				if (mlir::failed(source))
					return mlir::failure();
				auto targetType =
						evaluator.instantiate(typeOf(evaluator, op.getLhs()), op.getLoc());
				auto sourceType =
						evaluator.instantiate(op.getRhs().getType(), op.getLoc());
				if (mlir::failed(targetType) or mlir::failed(sourceType))
					return mlir::failure();
				return assignValue(
						evaluator, *target, *targetType, *source, *sourceType, op.getLoc());
			})
			.Case([&](DestroyOp op) -> Result {
				auto slot = evaluator.getSlot(op.getValue());
				if (mlir::failed(slot))
					return mlir::failure();
				auto type = evaluator.instantiate(
						typeOf(evaluator, op.getValue()), op.getLoc());
				if (mlir::failed(type))
					return mlir::failure();
				return destroyValue(evaluator, *slot, *type, op.getLoc());
			})
			.Case([&](ForFieldStatement op) -> Result {
				return interpretForField(op, evaluator);
			})
			.Case([&](TemplateInstantiationOp op) -> Result {
				return interpretTemplateInstantiation(op, evaluator);
			})
			.Case([&](StorageCast op) -> Result {
				auto slot = evaluator.getSlot(op.getOperand());
				if (mlir::failed(slot))
					return mlir::failure();
				evaluator.bind(op.getResult(), *slot);
				return mlir::success();
			})
			.Case([&](CanOp op) -> Result {
				auto callee = evaluator.getInitialized(op.getCallee());
				if (mlir::failed(callee))
					return mlir::failure();
				evaluator.setValue(op.getResult(), (*callee)->asPrecondition());
				return mlir::success();
			})
			.Case([&](CurrentFrameOp op) -> Result {
				evaluator.bind(op.getResult(), evaluator.getActionFrame());
				return mlir::success();
			})
			.Case([&](IsDoneOp op) -> Result {
				auto frame = evaluator.getSlot(op.getCoroFrame());
				if (mlir::failed(frame))
					return mlir::failure();
				auto done = isActionDone(*frame, op.getLoc());
				if (mlir::failed(done))
					return mlir::failure();
				evaluator.setValue(op.getResult(), CtValue::boolean(*done));
				return mlir::success();
			})
			.Case<ActionStatement, ActionsStatement>(
					[&](mlir::Operation* op) { return suspendAction(op, evaluator); })
			// holds the statements a subaction expands to, which run in place
			.Case([&](SubActionInfo op) -> Result {
				auto& body = op.getBody();
				if (body.empty())
					return mlir::success();
				return evaluator.runBlockFrom(body.front(), body.front().begin());
			})
			.Case([&](InitializerListOp op) -> Result {
				auto& body = op.getBody();
				if (mlir::failed(evaluator.runRegion(body)))
					return mlir::failure();
				auto yield = mlir::cast<Yield>(body.front().getTerminator());
				auto type = evaluator.instantiate(
						typeOf(evaluator, op.getResult()), op.getLoc());
				if (mlir::failed(type))
					return mlir::failure();
				auto element = mlir::cast<ArrayType>(*type).getUnderlying();
				evaluator.setValue(op.getResult(), makeUninitialized(*type));
				auto* list = evaluator.lookUpSlot(op.getResult());
				for (auto [index, value] : llvm::enumerate(yield.getArguments()))
				{
					auto source = evaluator.getSlot(value);
					if (mlir::failed(source))
						return mlir::failure();
					auto valueType = evaluator.instantiate(value.getType(), op.getLoc());
					if (mlir::failed(valueType))
						return mlir::failure();
					auto& field = list->getComposite()->fields[index];
					if (mlir::failed(
									initializeValue(evaluator, &field, element, op.getLoc())) or
							mlir::failed(assignValue(
									evaluator,
									&field,
									element,
									*source,
									*valueType,
									op.getLoc())))
						return mlir::failure();
				}
				return mlir::success();
			})
			.Case([&](ReturnStatement op) { return interpretReturn(op, evaluator); })
			.Case([&](ArrayAccess op) { return interpretArrayAccess(op, evaluator); })
			.Case([&](ValueUpcastOp op) { return interpretUpcast(op, evaluator); })
			.Case([&](IsOp op) { return interpretIs(op, evaluator); })
			.Case([&](CastOp op) { return interpretCast(op, evaluator); })
			.Case([&](BuiltinAssignOp op) {
				return interpretAssign(op.getLhs(), op.getRhs(), evaluator);
			})
			.Case([&](Constant op) -> Result {
				auto value = fromAttribute(
						op.getValue(), typeOf(evaluator, op.getResult()), op.getLoc());
				if (mlir::failed(value))
					return mlir::failure();
				evaluator.setValue(op.getResult(), std::move(*value));
				return mlir::success();
			})
			.Case([&](AssertOp op) -> Result {
				auto condition = evaluator.getBool(op.getAssertion());
				if (mlir::failed(condition))
					return mlir::failure();
				if (*condition)
					return mlir::success();
				return abort(op.getLoc(), op.getMessage(), evaluator);
			})
			.Case([&](IntegerLiteralUse op) -> Result {
				auto input = evaluator.instantiate(op.getInputType(), op.getLoc());
				if (mlir::failed(input))
					return mlir::failure();
				auto literal = mlir::dyn_cast<IntegerLiteralType>(*input);
				if (not literal)
					return mlir::emitError(op.getLoc())
								 << "internal error: the integer parameter "
								 << prettyType(op.getInputType()) << " is not known";
				auto type = mlir::cast<IntegerType>(typeOf(evaluator, op.getResult()));
				evaluator.setValue(
						op.getResult(),
						CtValue::integer(literal.getValue(), type.getSize()));
				return mlir::success();
			})
			.Case([&](ValueLiteralUse op) -> Result {
				auto input = evaluator.instantiate(op.getInputType(), op.getLoc());
				if (mlir::failed(input))
					return mlir::failure();
				auto literal = mlir::dyn_cast<ValueLiteralType>(*input);
				if (not literal)
					return mlir::emitError(op.getLoc())
								 << "internal error: the value parameter "
								 << prettyType(op.getInputType()) << " is not known";
				if (mlir::isa<mlir::FunctionType>(literal.getValueType()))
				{
					auto type = evaluator.instantiate(
							typeOf(evaluator, op.getResult()), op.getLoc());
					if (mlir::failed(type))
						return mlir::failure();
					auto fun = op.getReferencedFunction(
							literal, mlir::cast<mlir::FunctionType>(*type).getInputs());
					if (not fun)
						return mlir::failure();
					evaluator.setValue(op.getResult(), CtValue::function(fun));
					return mlir::success();
				}
				evaluator.setValue(
						op.getResult(),
						valueFromLiteral(literal.getValueType(), literal.getValue()));
				return mlir::success();
			})
			.Case([&](EnumUse op) {
				auto value = makeUninitialized(typeOf(evaluator, op.getResult()));
				auto content = CtValue::integer(op.getEnumValue(), 64);
				if (auto* composite = value.getComposite();
						composite != nullptr and not composite->fields.empty())
					composite->fields.front() = content;
				else
					value = content;
				evaluator.setValue(op.getResult(), std::move(value));
				return mlir::success();
			})
			.Case([&](BitAndOp op) {
				return interpretBitwise(op, evaluator, Bitwise::bitAnd);
			})
			.Case([&](BitOrOp op) {
				return interpretBitwise(op, evaluator, Bitwise::bitOr);
			})
			.Case([&](BitXorOp op) {
				return interpretBitwise(op, evaluator, Bitwise::bitXor);
			})
			.Case([&](LeftShiftOp op) {
				return interpretBitwise(op, evaluator, Bitwise::leftShift);
			})
			.Case([&](RightShiftOp op) {
				return interpretBitwise(op, evaluator, Bitwise::rightShift);
			})
			.Case([&](BitNotOp op) -> Result {
				auto operand = evaluator.getInitialized(op.getOperand());
				if (mlir::failed(operand))
					return mlir::failure();
				evaluator.setValue(
						op.getResult(),
						CtValue::integer(~(*operand)->getInt(), (*operand)->getWidth()));
				return mlir::success();
			})
			.Case([&](MallocOp op) -> Result {
				auto size = getInteger(evaluator, op.getSize());
				if (mlir::failed(size))
					return mlir::failure();
				if (*size < 0)
					return mlir::emitError(op.getLoc())
								 << "allocation of a negative number of elements";
				auto type =
						mlir::cast<OwningPtrType>(typeOf(evaluator, op.getResult()));
				evaluator.setValue(
						op.getResult(),
						CtValue::pointer(
								evaluator.getSession().allocate(type.getUnderlying(), *size)));
				return mlir::success();
			})
			.Case([&](FreeOp op) -> Result {
				auto slot = evaluator.getInitialized(op.getArgument());
				if (mlir::failed(slot))
					return mlir::failure();
				auto* block = (*slot)->getPointer();
				if (block == nullptr)
					return mlir::success();
				if (block->freed)
					return mlir::emitError(op.getLoc()) << "memory freed twice";
				block->freed = true;
				block->elements.clear();
				return mlir::success();
			})
			.Case([&](BuiltinMangledNameOp op) {
				evaluator.setValue(
						op.getResult(),
						CtValue(
								mlir::StringAttr::get(
										op.getContext(),
										typeToMangled(typeOf(evaluator, op.getValue())))));
				return mlir::success();
			})
			.Case(
					[&](AsByteArrayOp op) { return interpretAsByteArray(op, evaluator); })
			.Case([&](FromByteArrayOp op) {
				return interpretFromByteArray(op, evaluator);
			})
			// declarations nested in functions have no effect at run time
			.Case<
					TypeAliasOp,
					UsingTypeOp,
					Import,
					ClassDeclaration,
					TraitDefinition,
					EnumDeclarationOp>([](mlir::Operation*) { return mlir::success(); })
			.Default([&](mlir::Operation* op) {
				return mlir::emitError(op->getLoc())
							 << "operation cannot be interpreted: "
							 << op->getName().getStringRef();
			});
}

namespace
{
	// Calls generated by the compiler, such as those to implicit init and
	// assign functions, are not shown in stack traces.
	bool isGenerated(mlir::Operation* function)
	{
		return function->hasAttr("synthetic");
	}

	// the name of the function a frame runs; the instances of templates also
	// give the types of their arguments, as emit(Field<"slots">, Board), and what
	// was written in the call if that is not enough, as make<Int>()
	std::string nameOf(const CtSession::Frame& frame)
	{
		if (auto action = mlir::dyn_cast<ActionFunction>(frame.function))
			return action.getUnmangledName().str();
		auto fun = mlir::dyn_cast<FunctionOp>(frame.function);
		if (not fun)
			return "function";
		std::string name = fun.getUnmangledName().str();
		if (fun.getTemplateParameters().empty() or not frame.instance)
			return name;
		llvm::raw_string_ostream OS(name);
		if (not frame.instance.arguments.empty())
		{
			OS << "<";
			llvm::interleaveComma(
					frame.instance.arguments, OS, [&](mlir::Type type) {
						OS << prettyType(type);
					});
			OS << ">";
		}
		OS << "(";
		llvm::interleaveComma(
				frame.instance.signature.getInputs(), OS, [&](mlir::Type type) {
					OS << prettyType(type);
				});
		OS << ")";
		return name;
	}

	// Adds to an error a note for each call that led to it, the innermost
	// first.
	void attachStackTrace(mlir::Diagnostic& diagnostic, CtSession& session)
	{
		// the outermost frame is main, which nobody called
		struct Call
		{
			mlir::Location location;
			std::string caller;
		};
		llvm::SmallVector<Call, 8> calls;
		auto& stack = session.callStack;
		// an error in a template says which instance it is in
		if (not stack.empty())
			if (auto fun = mlir::dyn_cast<FunctionOp>(stack.back().function);
					fun and not fun.getTemplateParameters().empty() and
					not isGenerated(fun))
				diagnostic.attachNote() << "in " << nameOf(stack.back());
		for (size_t index = stack.size(); index > 1; index--)
		{
			auto& caller = stack[index - 2];
			if (not isGenerated(caller.function))
				calls.push_back({ stack[index - 1].callLocation, nameOf(caller) });
		}

		// deep recursions show only the calls at their two ends
		constexpr size_t shown = 10;
		for (auto [index, call] : llvm::enumerate(calls))
		{
			if (calls.size() > 2 * shown and index == shown)
				diagnostic.attachNote()
						<< "... " << calls.size() - 2 * shown << " more calls";
			if (calls.size() > 2 * shown and index >= shown and
					index < calls.size() - shown)
				continue;
			diagnostic.attachNote(call.location) << "called from " << call.caller;
		}
	}
}	 // namespace

mlir::FailureOr<int64_t> mlir::rlc::interpretMain(
		mlir::ModuleOp module, llvm::raw_ostream& output,
		llvm::StringRef entry, bool interactive)
{
	CtSessionScope scope(CtSession::Mode::interpret);
	FunctionNamesScope names(module);
	auto& session = scope.get();
	assert(session.isInterpreting());
	session.setOutput(&output);
	session.maxLoopIterations = -1;
	// the other handlers print the error with the stack trace attached
	mlir::ScopedDiagnosticHandler stackTraces(
			module.getContext(), [&](mlir::Diagnostic& diagnostic) {
				if (diagnostic.getSeverity() == mlir::DiagnosticSeverity::Error)
					attachStackTrace(diagnostic, session);
				return mlir::failure();
			});
	session.maxCallDepth = 20000;

	mlir::Operation* main = nullptr;
	if (interactive)
	{
		for (auto action : module.getOps<ActionFunction>())
			if (action.getUnmangledName() == entry and
					action.getMainActionType().getNumInputs() == 0)
				main = action;
	}
	else
	{
		for (auto fun : module.getOps<FunctionOp>())
			if (fun.getUnmangledName() == entry and not fun.getIsMemberFunction() and
					fun.getFunctionType().getNumInputs() == 0 and not fun.isDeclaration())
				main = fun;
	}
	if (main == nullptr)
		return mlir::emitError(module.getLoc())
					 << "the program has no " << (interactive ? "action " : "function ")
					 << entry << " without arguments";

	// as compiled programs do, globals initialized by a call are initialized
	// before main, in dependency order
	auto globals = orderGlobalInitializers(module);
	if (mlir::failed(globals))
		return mlir::failure();
	CompileTimeEvaluator initializer(module, main->getLoc());
	for (auto global : *globals)
		if (interpretModuleValue(global.getResult(), initializer) == nullptr)
		{
			output.flush();
			return mlir::failure();
		}

	if (interactive)
		return interactWithAction(module, mlir::cast<ActionFunction>(main), output);
	auto result = callFunction(module, main, {}, main->getLoc());
	if (mlir::failed(result))
	{
		output.flush();
		return mlir::failure();
	}

	// a returned string is the output, as written by a generator
	auto results = mlir::cast<FunctionOp>(main).getFunctionType().getResults();
	if (not results.empty())
		if (auto type = mlir::dyn_cast<ClassType>(results[0]);
				type and type.getName() == "String")
		{
			auto text = readString(*result, 0, main->getLoc());
			if (mlir::failed(text))
				return mlir::failure();
			output << *text;
		}
	output.flush();
	module->setAttr(
			exportsAttrName,
			mlir::ArrayAttr::get(module.getContext(), session.exports.getArrayRef()));
	if (result->getKind() == CtValue::Kind::integer)
		return result->getInt();
	return 0;
}

// pass

namespace mlir::rlc
{
#define GEN_PASS_DEF_INTERPRETPASS
#include "rlc/dialect/Passes.inc"

	struct InterpretPass: impl::InterpretPassBase<InterpretPass>
	{
		using impl::InterpretPassBase<InterpretPass>::InterpretPassBase;

		// A generator of source code uses what only the interpreter can run, and
		// nobody runs it again, so it is not part of the compiled program.
		mlir::LogicalResult prepareToCompile(int64_t result)
		{
			if (result != 0)
				return mlir::emitError(getOperation().getLoc())
							 << entry << " returned " << result
							 << " while it was interpreted, so the program is not compiled";
			for (auto fun :
					 llvm::make_early_inc_range(getOperation().getOps<FunctionOp>()))
				if (entry != "main" and fun.getUnmangledName() == entry and
						not fun.getIsMemberFunction() and
						fun.getFunctionType().getNumInputs() == 0 and
						fun.getResult().use_empty())
					fun.erase();
			return mlir::success();
		}

		void runOnOperation() override
		{
			mlir::FailureOr<int64_t> result = mlir::failure();
			auto module = getOperation();
			auto* stream = OS != nullptr ? OS : &llvm::outs();
			// interpreted calls nest several native frames, so the interpreter
			// runs on a thread with a large stack
			llvm::thread runner(
					std::optional<unsigned>(1024u * 1024u * 1024u),
					[&]() { result = interpretMain(module, *stream, entry, interactive); });
			runner.join();
			if (mlir::failed(result))
			{
				signalPassFailure();
				return;
			}
			if (exit_code != nullptr)
				*exit_code = *result;
			if (keep_compiling and mlir::failed(prepareToCompile(*result)))
				signalPassFailure();
		}
	};
}	 // namespace mlir::rlc
