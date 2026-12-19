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
#include "rlc/dialect/CompileTimeEvaluator.hpp"

#include "mlir/IR/AttrTypeSubElements.h"
#include "mlir/IR/Diagnostics.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/SymbolTable.h"

using namespace mlir::rlc;

namespace
{
	// Evaluations nested deeper than this are assumed to never terminate.
	constexpr int maxEvaluationDepth = 128;
	thread_local int evaluationDepth = 0;

	using ReplaceResult = std::optional<std::pair<mlir::Type, mlir::WalkResult>>;

	mlir::LogicalResult unsupported(mlir::Operation* op)
	{
		return mlir::emitError(op->getLoc())
					 << "operation cannot be evaluated by the compiler: "
					 << op->getName().getStringRef();
	}

	std::string prettyAttribute(mlir::Attribute attr)
	{
		if (auto type = mlir::dyn_cast<mlir::TypeAttr>(attr))
			return prettyType(type.getValue());
		if (auto boolean = mlir::dyn_cast<mlir::BoolAttr>(attr))
			return boolean.getValue() ? "true" : "false";
		if (auto integer = mlir::dyn_cast<mlir::IntegerAttr>(attr))
			return std::to_string(integer.getInt());
		if (auto real = mlir::dyn_cast<mlir::FloatAttr>(attr))
		{
			llvm::SmallString<16> text;
			real.getValue().toString(text);
			// keep floats distinguishable from integers
			if (llvm::StringRef(text).find_first_of(".eEni") == llvm::StringRef::npos)
				text.append(".0");
			return text.str().str();
		}
		if (auto string = mlir::dyn_cast<mlir::StringAttr>(attr))
			return string.getValue().str();
		if (auto list = mlir::dyn_cast<mlir::ArrayAttr>(attr))
		{
			std::string text = "[";
			for (auto [index, element] : llvm::enumerate(list))
			{
				if (index != 0)
					text += ", ";
				if (mlir::isa<mlir::StringAttr>(element))
					text += "\"" + prettyAttribute(element) + "\"";
				else
					text += prettyAttribute(element);
			}
			return text + "]";
		}
		return "<unknown>";
	}

	// a value as written in source code, strings are quoted when quoted is
	// true
	std::string prettyValue(const CtValue& value, bool quoted = false)
	{
		if (auto* object = value.getObject())
		{
			std::string text = prettyType(object->type) + "{";
			for (auto [index, member, field] :
					 llvm::enumerate(object->type.getMembers(), object->fields))
			{
				if (index != 0)
					text += ", ";
				text += member.getName().str() + ": " + prettyValue(field, true);
			}
			return text + "}";
		}
		if (not value.isAssigned())
			return "unassigned";
		auto attribute = value.getAttribute();
		if (quoted and mlir::isa<mlir::StringAttr>(attribute))
			return "\"" + prettyAttribute(attribute) + "\"";
		return prettyAttribute(attribute);
	}

	std::string prettyCall(llvm::StringRef name, llvm::ArrayRef<CtValue> args)
	{
		std::string text = name.str() + "(";
		for (auto [index, argument] : llvm::enumerate(args))
		{
			if (index != 0)
				text += ", ";
			text += prettyValue(argument, true);
		}
		return text + ")";
	}

	// The name of the kind of the values that match kind, for errors.
	std::string kindName(mlir::Type kind)
	{
		if (mlir::isa<TypeType>(kind))
			return "a type";
		return withArticle(prettyType(kind));
	}

	bool matchesKind(const CtValue& value, mlir::Type kind)
	{
		if (auto* object = value.getObject())
			return object->type == kind;
		auto argument = value.getAttribute();
		if (argument == nullptr)
			return false;
		if (mlir::isa<TypeType>(kind))
			return mlir::isa<mlir::TypeAttr>(argument);
		if (mlir::isa<BoolType>(kind))
			return mlir::isa<mlir::BoolAttr>(argument);
		if (mlir::isa<IntegerType>(kind))
			return mlir::isa<mlir::IntegerAttr>(argument) and
						 not mlir::isa<mlir::BoolAttr>(argument);
		if (mlir::isa<FloatType>(kind))
			return mlir::isa<mlir::FloatAttr>(argument);
		if (mlir::isa<StringLiteralType>(kind))
			return mlir::isa<mlir::StringAttr>(argument);
		return false;
	}
}	 // namespace

// values

namespace
{
	thread_local CtSession* currentSession = nullptr;
}

CtSessionScope::CtSessionScope()
{
	if (currentSession == nullptr)
	{
		owned = std::make_unique<CtSession>();
		currentSession = owned.get();
	}
	session = currentSession;
}

CtSessionScope::~CtSessionScope()
{
	if (owned != nullptr)
		currentSession = nullptr;
}

CtValue* CtSession::newSlot(CtValue initial)
{
	slots.push_back(initial);
	return &slots.back();
}

CtObject* CtSession::newObject(ClassType type)
{
	objects.push_back(CtObject{ type, {} });
	auto* object = &objects.back();
	object->fields.resize(type.getMembers().size());
	return object;
}

CtValue CtSession::copy(const CtValue& value)
{
	auto* original = value.getObject();
	if (original == nullptr)
		return value;
	auto* object = newObject(original->type);
	for (auto [field, source] : llvm::zip(object->fields, original->fields))
		field = copy(source);
	return object;
}

void CtSession::assign(CtValue* slot, const CtValue& value)
{
	auto* target = slot->getObject();
	auto* source = value.getObject();
	if (target != nullptr and source != nullptr and target != source and
			target->type == source->type)
	{
		for (auto [field, sourceField] : llvm::zip(target->fields, source->fields))
			assign(&field, sourceField);
		return;
	}
	if (target == source and target != nullptr)
		return;
	*slot = copy(value);
}

// evaluator

CompileTimeEvaluator::CompileTimeEvaluator(
		mlir::ModuleOp module,
		CompileTimeFunctionOp fun,
		llvm::ArrayRef<CtValue*> arguments,
		mlir::Location callLocation)
		: module(module), fun(fun), callLocation(callLocation)
{
	for (auto [parameter, argument] :
			 llvm::zip(fun.getBody().front().getArguments(), arguments))
		bind(parameter, argument);
}

CompileTimeEvaluator::CompileTimeEvaluator(
		mlir::ModuleOp module, mlir::Location location)
		: module(module), fun(nullptr), callLocation(location)
{
}

mlir::FailureOr<CtValue> CompileTimeEvaluator::run()
{
	assert(fun != nullptr);
	if (mlir::failed(runRegion(fun.getBody())))
		return mlir::failure();
	if (returned.has_value())
		return *returned;
	// functions that return nothing can reach their end
	if (mlir::isa<VoidType>(fun.getFunctionType().getResult(0)))
		return CtValue();
	mlir::emitError(
			callLocation,
			"compile time function " + fun.getUnmangledName() +
					" reached its end without returning");
	return mlir::failure();
}

mlir::LogicalResult CompileTimeEvaluator::runRegion(mlir::Region& region)
{
	if (region.empty())
		return mlir::success();
	for (auto& op : region.front())
	{
		if (returned.has_value() or jump != Jump::none)
			return mlir::success();
		auto evaluable = mlir::dyn_cast<CompileTimeEvaluable>(op);
		if (not evaluable)
			return unsupported(&op);
		current = &op;
		if (mlir::failed(evaluable.evaluate(*this)))
			return mlir::failure();
	}
	return mlir::success();
}

mlir::FailureOr<mlir::Value> CompileTimeEvaluator::runExpression(
		mlir::Region& region)
{
	yielded.clear();
	if (mlir::failed(runRegion(region)))
		return mlir::failure();
	// errors about the yielded value point to the statement using it
	current = region.getParentOp();
	if (yielded.size() != 1)
		return unsupported(region.getParentOp());
	return yielded.front();
}

mlir::FailureOr<bool> CompileTimeEvaluator::runCondition(mlir::Region& region)
{
	auto value = runExpression(region);
	if (mlir::failed(value))
		return mlir::failure();
	return getBool(*value);
}

mlir::FailureOr<std::string> CompileTimeEvaluator::print(
		mlir::Value value, mlir::Location location)
{
	if (auto* slot = lookUpSlot(value); slot != nullptr and slot->isAssigned())
		return prettyValue(*slot);

	auto argument = mlir::dyn_cast<mlir::BlockArgument>(value);
	if (fun != nullptr and argument != nullptr and
			argument.getOwner() == &fun.getBody().front())
	{
		auto type = instantiate(argument.getType(), location);
		if (mlir::failed(type))
			return mlir::failure();
		return prettyType(*type);
	}

	return mlir::emitError(location) << "this value is not known at compile time";
}

CtValue* CompileTimeEvaluator::lookUpSlot(mlir::Value value)
{
	return slots.lookup(value);
}

void CompileTimeEvaluator::bind(mlir::Value value, CtValue* slot)
{
	slots[value] = slot;
	registerPlaceholder(value, slot);
}

void CompileTimeEvaluator::setValue(mlir::Value value, CtValue result)
{
	if (auto* slot = lookUpSlot(value))
	{
		*slot = result;
		return;
	}
	bind(value, getSession().newSlot(result));
}

void CompileTimeEvaluator::assign(CtValue* slot, const CtValue& result)
{
	getSession().assign(slot, result);
}

void CompileTimeEvaluator::registerPlaceholder(mlir::Value value, CtValue* slot)
{
	// type parameters and locals holding types are used in type positions
	// through the placeholder that is their type
	if (auto placeholder = mlir::dyn_cast<TemplateParameterType>(value.getType());
			placeholder and not placeholder.getIsIntLiteral())
	{
		placeholderSlots[placeholder] = slot;
		return;
	}

	// Int parameters and locals can be used as array sizes, as in T[n]
	auto integer = mlir::dyn_cast<IntegerType>(value.getType());
	if (not integer or integer.getSize() != 64)
		return;
	llvm::StringRef name;
	if (auto declaration = value.getDefiningOp<DeclarationStatement>())
		name = declaration.getSymName();
	else if (
			auto argument = mlir::dyn_cast<mlir::BlockArgument>(value);
			argument and fun != nullptr and
			argument.getOwner() == &fun.getBody().front())
		name = fun.getArgNames()[argument.getArgNumber()];
	else
		return;
	placeholderSlots[TemplateParameterType::get(
			value.getContext(), name, nullptr, true)] = slot;
}

void CompileTimeEvaluator::refreshSubstitutions()
{
	for (auto [placeholder, slot] : placeholderSlots)
	{
		auto attribute = slot->getAttribute();
		mlir::Type replacement;
		if (auto type = mlir::dyn_cast_or_null<mlir::TypeAttr>(attribute))
			replacement = type.getValue();
		else if (
				auto integer = mlir::dyn_cast_or_null<mlir::IntegerAttr>(attribute);
				integer and not mlir::isa<mlir::BoolAttr>(attribute))
			replacement =
					IntegerLiteralType::get(placeholder.getContext(), integer.getInt());
		if (replacement != nullptr and
				substitutions.lookup(placeholder) != replacement)
			substitutions.add(placeholder, replacement);
	}
}

mlir::FailureOr<CtValue> CompileTimeEvaluator::getValue(mlir::Value value)
{
	if (auto* slot = lookUpSlot(value))
	{
		if (slot->isAssigned())
			return *slot;
		return mlir::emitError(currentLocation())
					 << "this value is read before it is assigned";
	}
	// a value typed by the type it stands for, such as a type expression
	if (isCompileTimeTypeValue(value) and
			not mlir::isa<TypeType>(value.getType()))
	{
		auto type = instantiate(value.getType(), currentLocation());
		if (mlir::failed(type))
			return mlir::failure();
		return CtValue(mlir::TypeAttr::get(*type));
	}
	return unknownValue(value);
}

mlir::FailureOr<mlir::Type> CompileTimeEvaluator::getType(mlir::Value value)
{
	if (auto* slot = lookUpSlot(value))
	{
		if (auto type =
						mlir::dyn_cast_or_null<mlir::TypeAttr>(slot->getAttribute()))
			return type.getValue();
		if (not slot->isAssigned())
			return mlir::emitError(currentLocation())
						 << "this value is read before it is assigned";
	}
	if (mlir::isa<TypeType>(value.getType()))
		return unknownValue(value);
	return instantiate(value.getType(), currentLocation());
}

mlir::Location CompileTimeEvaluator::currentLocation()
{
	if (current != nullptr)
		return current->getLoc();
	return callLocation;
}

mlir::FailureOr<bool> CompileTimeEvaluator::getBool(mlir::Value value)
{
	auto result = getValue(value);
	if (mlir::failed(result))
		return mlir::failure();
	if (auto attr =
					mlir::dyn_cast_or_null<mlir::BoolAttr>(result->getAttribute()))
		return attr.getValue();
	auto* op = value.getDefiningOp();
	return unsupported(op != nullptr ? op : fun.getOperation());
}

mlir::FailureOr<mlir::Attribute> CompileTimeEvaluator::getAttribute(
		mlir::Value value)
{
	auto result = getValue(value);
	if (mlir::failed(result))
		return mlir::failure();
	if (auto* object = result->getObject())
		return mlir::emitError(currentLocation())
					 << "an instance of " << prettyType(object->type)
					 << " cannot be used here";
	return result->getAttribute();
}

mlir::LogicalResult CompileTimeEvaluator::unknownValue(mlir::Value value)
{
	mlir::Location location = callLocation;
	if (current != nullptr)
		location = current->getLoc();
	else if (auto* op = value.getDefiningOp())
		location = op->getLoc();
	return mlir::emitError(location) << "this value is not known at compile time";
}

void CompileTimeEvaluator::setYielded(mlir::ValueRange values)
{
	yielded.assign(values.begin(), values.end());
}

mlir::FailureOr<mlir::Type> CompileTimeEvaluator::instantiate(
		mlir::Type type, mlir::Location location)
{
	refreshSubstitutions();
	return evaluateCalls(substitutions.apply(type), location);
}

mlir::FailureOr<mlir::Type> CompileTimeEvaluator::evaluateCalls(
		mlir::Type type, mlir::Location location)
{
	bool failed = false;
	auto result = type.replace([&](mlir::Type sub) -> ReplaceResult {
		if (failed)
			return std::pair{ sub, mlir::WalkResult::skip() };

		auto evaluateInner = [&](mlir::Type inner) -> ReplaceResult {
			auto evaluated = evaluateCalls(inner, location);
			failed = mlir::failed(evaluated);
			return std::pair{ failed ? sub : *evaluated, mlir::WalkResult::skip() };
		};

		if (auto alias = mlir::dyn_cast<AliasType>(sub))
			return evaluateInner(alias.getUnderlying());

		auto call = mlir::dyn_cast<TypeCallType>(sub);
		if (not call)
			return std::nullopt;
		if (call.getResult() != nullptr)
			return evaluateInner(call.getResult());

		llvm::SmallVector<mlir::Type, 2> arguments;
		for (auto argument : call.getArguments())
		{
			auto evaluated = evaluateCalls(argument, location);
			if (mlir::failed(evaluated))
			{
				failed = true;
				return std::pair{ sub, mlir::WalkResult::skip() };
			}
			arguments.push_back(*evaluated);
		}

		auto evaluated = evaluateCompileTimeTypeCall(
				module, call.getName(), arguments, location);
		failed = evaluated == nullptr;
		return std::pair{ failed ? sub : evaluated, mlir::WalkResult::skip() };
	});
	if (failed)
		return mlir::failure();
	return result;
}

ValueTable& CompileTimeEvaluator::getSymbolTable()
{
	if (builder == nullptr)
		builder = std::make_unique<ModuleBuilder>(module);
	return builder->getSymbolTable();
}

// operations

mlir::LogicalResult IfStatement::evaluate(CompileTimeEvaluator& evaluator)
{
	auto condition = evaluator.runCondition(getCondition());
	if (mlir::failed(condition))
		return mlir::failure();
	return evaluator.runRegion(*condition ? getTrueBranch() : getElseBranch());
}

mlir::LogicalResult StatementList::evaluate(CompileTimeEvaluator& evaluator)
{
	return evaluator.runRegion(getBody());
}

namespace
{
	// Loops that run longer than this are assumed to never terminate.
	constexpr int64_t maxLoopIterations = 1000000;
}	 // namespace

mlir::LogicalResult ExpressionStatement::evaluate(
		CompileTimeEvaluator& evaluator)
{
	return evaluator.runRegion(getBody());
}

mlir::LogicalResult DeclarationStatement::evaluate(
		CompileTimeEvaluator& evaluator)
{
	auto value = evaluator.runExpression(getBody());
	if (mlir::failed(value))
		return mlir::failure();
	// a variable holding a type, declared as let t : type, starts unassigned
	if (auto* slot = evaluator.lookUpSlot(*value);
			slot != nullptr and not slot->isAssigned() and
			value->getDefiningOp<ConstructOp>())
	{
		evaluator.setValue(getResult(), CtValue());
		return mlir::success();
	}
	auto result = evaluator.getValue(*value);
	if (mlir::failed(result))
		return mlir::failure();
	evaluator.setValue(getResult(), evaluator.getSession().copy(*result));
	return mlir::success();
}

// the value a variable declared without initializer starts with
static mlir::FailureOr<CtValue> defaultValue(
		CompileTimeEvaluator& evaluator, mlir::Type type, mlir::Location location)
{
	auto* context = type.getContext();
	if (auto integer = mlir::dyn_cast<IntegerType>(type))
		return CtValue(
				mlir::IntegerAttr::get(
						mlir::IntegerType::get(context, integer.getSize()), 0));
	if (mlir::isa<BoolType>(type))
		return CtValue(mlir::BoolAttr::get(context, false));
	if (mlir::isa<FloatType>(type))
		return CtValue(mlir::FloatAttr::get(mlir::Float64Type::get(context), 0.0));
	if (mlir::isa<StringLiteralType>(type))
		return CtValue(mlir::StringAttr::get(context, ""));
	// a type variable must be assigned before it is read
	if (mlir::isa<TypeType, TemplateParameterType>(type))
		return CtValue();
	if (auto cls = mlir::dyn_cast<ClassType>(type))
	{
		auto* object = evaluator.getSession().newObject(cls);
		for (auto [field, member] : llvm::zip(object->fields, cls.getMembers()))
		{
			auto initial = defaultValue(evaluator, member.getType(), location);
			if (mlir::failed(initial))
				return mlir::failure();
			field = *initial;
		}
		return CtValue(object);
	}
	return mlir::emitError(location)
				 << "values of type " << prettyType(type)
				 << " cannot be created in compile time functions";
}

mlir::LogicalResult ConstructOp::evaluate(CompileTimeEvaluator& evaluator)
{
	auto type = evaluator.instantiate(getResult().getType(), getLoc());
	if (mlir::failed(type))
		return mlir::failure();
	auto value = defaultValue(evaluator, *type, getLoc());
	if (mlir::failed(value))
		return mlir::failure();
	evaluator.setValue(getResult(), *value);
	return mlir::success();
}

mlir::LogicalResult ImplicitAssignOp::evaluate(CompileTimeEvaluator& evaluator)
{
	auto* slot = evaluator.lookUpSlot(getLhs());
	auto* defining = getLhs().getDefiningOp();
	bool assignable =
			slot != nullptr and
			(mlir::isa<mlir::BlockArgument>(getLhs()) or
			 mlir::isa<DeclarationStatement, ConstructOp, MemberAccess>(defining));
	if (not assignable)
		return mlir::emitError(getLoc())
					 << "only variables, parameters and their fields can be "
							"assigned in compile time functions";
	auto value = evaluator.getValue(getRhs());
	if (mlir::failed(value))
		return mlir::failure();
	evaluator.assign(slot, *value);
	return mlir::success();
}

mlir::LogicalResult WhileStatement::evaluate(CompileTimeEvaluator& evaluator)
{
	for (int64_t iteration = 0; iteration != maxLoopIterations; iteration++)
	{
		auto condition = evaluator.runCondition(getCondition());
		if (mlir::failed(condition))
			return mlir::failure();
		if (not *condition)
			return mlir::success();
		if (mlir::failed(evaluator.runRegion(getBody())))
			return mlir::failure();
		if (evaluator.hasReturned())
			return mlir::success();
		if (evaluator.takeJump() == CompileTimeEvaluator::Jump::breakLoop)
			return mlir::success();
	}
	return mlir::emitError(getLoc())
				 << "loop did not terminate after " << maxLoopIterations
				 << " iterations during compile time evaluation";
}

// iterates over a list returned by a reflection builtin, such as
// for F in field_types(T)
mlir::LogicalResult ForLoopStatement::evaluate(CompileTimeEvaluator& evaluator)
{
	auto range = evaluator.runExpression(getRangeExpression());
	if (mlir::failed(range))
		return mlir::failure();
	auto list = evaluator.getAttribute(*range);
	if (mlir::failed(list))
		return mlir::failure();
	auto elements = mlir::dyn_cast<mlir::ArrayAttr>(*list);
	if (not elements)
		return unsupported(getOperation());

	auto variable = getBody().front().getOps<ForLoopVarDeclOp>();
	assert(not variable.empty());
	for (auto element : elements)
	{
		evaluator.setValue((*variable.begin()).getResult(), element);
		if (mlir::failed(evaluator.runRegion(getBody())))
			return mlir::failure();
		if (evaluator.hasReturned())
			return mlir::success();
		if (evaluator.takeJump() == CompileTimeEvaluator::Jump::breakLoop)
			return mlir::success();
	}
	return mlir::success();
}

// the value of the variable is set by its loop
mlir::LogicalResult ForLoopVarDeclOp::evaluate(CompileTimeEvaluator&)
{
	return mlir::success();
}

mlir::LogicalResult BreakStatement::evaluate(CompileTimeEvaluator& evaluator)
{
	evaluator.setJump(CompileTimeEvaluator::Jump::breakLoop);
	return mlir::success();
}

mlir::LogicalResult ContinueStatement::evaluate(CompileTimeEvaluator& evaluator)
{
	evaluator.setJump(CompileTimeEvaluator::Jump::continueLoop);
	return mlir::success();
}

// indexes a list returned by a reflection builtin, such as field_types(T)[i]
mlir::LogicalResult ArrayAccess::evaluate(CompileTimeEvaluator& evaluator)
{
	auto list = evaluator.getAttribute(getValue());
	auto index = evaluator.getAttribute(getMemberIndex());
	if (mlir::failed(list) or mlir::failed(index))
		return mlir::failure();
	auto elements = mlir::dyn_cast<mlir::ArrayAttr>(*list);
	auto position = mlir::dyn_cast<mlir::IntegerAttr>(*index);
	if (not elements or not position)
		return unsupported(getOperation());
	int64_t value = position.getInt();
	if (value < 0 or value >= static_cast<int64_t>(elements.size()))
		return mlir::emitError(getLoc())
					 << "index " << value << " is out of range of a list of "
					 << elements.size() << " elements during compile time evaluation";
	evaluator.setValue(getResult(), elements[value]);
	return mlir::success();
}

// the result references the field, so assigning it changes the object
mlir::LogicalResult MemberAccess::evaluate(CompileTimeEvaluator& evaluator)
{
	auto value = evaluator.getValue(getValue());
	if (mlir::failed(value))
		return mlir::failure();
	auto* object = value->getObject();
	if (object == nullptr)
		return unsupported(getOperation());
	auto index = getMemberIndex();
	assert(index < object->fields.size());
	evaluator.bind(getResult(), &object->fields[index]);
	return mlir::success();
}

mlir::LogicalResult ReturnTypeStatement::evaluate(
		CompileTimeEvaluator& evaluator)
{
	auto result = evaluator.instantiate(getReturned(), getLoc());
	if (mlir::failed(result))
		return mlir::failure();
	evaluator.setReturned(CtValue(mlir::TypeAttr::get(*result)));
	return mlir::success();
}

mlir::LogicalResult ReturnStatement::evaluate(CompileTimeEvaluator& evaluator)
{
	// return without a value, in a function that returns nothing
	if (getBody().empty() or getBody().front().empty() or
			getBody().front().back().getNumOperands() == 0)
	{
		if (mlir::failed(evaluator.runRegion(getBody())))
			return mlir::failure();
		evaluator.setReturned(CtValue());
		return mlir::success();
	}
	auto value = evaluator.runExpression(getBody());
	if (mlir::failed(value))
		return mlir::failure();
	auto result = evaluator.getValue(*value);
	if (mlir::failed(result))
		return mlir::failure();
	evaluator.setReturned(evaluator.getSession().copy(*result));
	return mlir::success();
}

mlir::LogicalResult StringLiteralOp::evaluate(CompileTimeEvaluator& evaluator)
{
	evaluator.setValue(getResult(), getValueAttr());
	return mlir::success();
}

mlir::LogicalResult TypeExpressionOp::evaluate(CompileTimeEvaluator& evaluator)
{
	auto type = evaluator.instantiate(getResult().getType(), getLoc());
	if (mlir::failed(type))
		return mlir::failure();
	evaluator.setValue(getResult(), mlir::TypeAttr::get(*type));
	return mlir::success();
}

mlir::LogicalResult CompileTimeCallOp::evaluate(CompileTimeEvaluator& evaluator)
{
	if (auto value = getValueAttr())
	{
		evaluator.setValue(getResult(), value);
		return mlir::success();
	}

	auto signature = lookUpCompileTimeSignature(
			getOperation()->getParentOfType<mlir::ModuleOp>(), getCalleeName());
	if (signature == nullptr)
		return mlir::emitError(getLoc())
					 << "No known compile time function named " << getCalleeName();

	// arguments that are variables are passed by reference, the others
	// through a temporary slot
	llvm::SmallVector<CtValue*, 2> arguments;
	for (auto [argument, kind] : llvm::zip(getArgs(), signature.getInputs()))
	{
		if (auto* slot = evaluator.lookUpSlot(argument);
				slot != nullptr and slot->isAssigned())
		{
			arguments.push_back(slot);
			continue;
		}
		if (mlir::isa<TypeType>(kind))
		{
			auto type = evaluator.getType(argument);
			if (mlir::failed(type))
				return mlir::failure();
			arguments.push_back(
					evaluator.getSession().newSlot(mlir::TypeAttr::get(*type)));
			continue;
		}
		auto value = evaluator.getValue(argument);
		if (mlir::failed(value))
			return mlir::failure();
		arguments.push_back(evaluator.getSession().newSlot(*value));
	}

	auto result = evaluateCompileTimeCall(
			getOperation()->getParentOfType<mlir::ModuleOp>(),
			getCalleeName(),
			arguments,
			getLoc());
	if (mlir::failed(result))
		return mlir::failure();
	evaluator.setValue(getResult(), *result);
	return mlir::success();
}

mlir::LogicalResult Yield::evaluate(CompileTimeEvaluator& evaluator)
{
	evaluator.setYielded(getArguments());
	return mlir::success();
}

mlir::LogicalResult Comment::evaluate(CompileTimeEvaluator&)
{
	return mlir::success();
}

// these carry no compile time value, the operations using them only look at
// the types of their results.
mlir::LogicalResult ValueUpcastOp::evaluate(CompileTimeEvaluator&)
{
	return mlir::success();
}

mlir::LogicalResult TemplateInstantiationOp::evaluate(CompileTimeEvaluator&)
{
	return mlir::success();
}

mlir::LogicalResult StaticPrintOp::evaluate(CompileTimeEvaluator& evaluator)
{
	std::string text;
	if (getPrintedType().has_value())
	{
		auto type = evaluator.instantiate(*getPrintedType(), getLoc());
		if (mlir::failed(type))
			return mlir::failure();
		text = prettyType(*type);
	}
	else
	{
		auto value = evaluator.runExpression(getBody());
		if (mlir::failed(value))
			return mlir::failure();
		auto printed = evaluator.print(*value, getLoc());
		if (mlir::failed(printed))
			return mlir::failure();
		text = *printed;
	}
	mlir::emitRemark(getLoc()) << text;
	return mlir::success();
}

bool Constant::isCompileTimeEvaluable()
{
	return mlir::isa<mlir::BoolAttr, mlir::IntegerAttr, mlir::FloatAttr>(
			getValue());
}

mlir::LogicalResult Constant::evaluate(CompileTimeEvaluator& evaluator)
{
	if (not isCompileTimeEvaluable())
		return unsupported(getOperation());
	evaluator.setValue(getResult(), getValue());
	return mlir::success();
}

mlir::LogicalResult IsOp::evaluate(CompileTimeEvaluator& evaluator)
{
	auto subject = evaluator.getType(getExpression());
	auto target = evaluator.instantiate(getTypeOrTrait(), getLoc());
	if (mlir::failed(subject) or mlir::failed(target))
		return mlir::failure();
	bool result = *subject == *target;
	if (auto trait = mlir::dyn_cast<TraitMetaType>(*target))
		result =
				trait.typeRespectsTrait(getLoc(), *subject, evaluator.getSymbolTable())
						.succeeded();
	evaluator.setValue(getResult(), mlir::BoolAttr::get(getContext(), result));
	return mlir::success();
}

mlir::LogicalResult IsAlternativeTypeOp::evaluate(
		CompileTimeEvaluator& evaluator)
{
	auto subject = evaluator.getType(getInput());
	if (mlir::failed(subject))
		return mlir::failure();
	evaluator.setValue(
			getResult(),
			mlir::BoolAttr::get(getContext(), mlir::isa<AlternativeType>(*subject)));
	return mlir::success();
}

mlir::LogicalResult BracketsOp::evaluate(CompileTimeEvaluator& evaluator)
{
	auto operand = evaluator.getBool(getInput());
	if (mlir::failed(operand))
		return mlir::failure();
	evaluator.setValue(getResult(), mlir::BoolAttr::get(getContext(), *operand));
	return mlir::success();
}

mlir::LogicalResult NotOp::evaluate(CompileTimeEvaluator& evaluator)
{
	auto operand = evaluator.getBool(getOperand());
	if (mlir::failed(operand))
		return mlir::failure();
	evaluator.setValue(
			getResult(), mlir::BoolAttr::get(getContext(), not *operand));
	return mlir::success();
}

static mlir::LogicalResult evaluateBinary(
		mlir::Operation* op, CompileTimeEvaluator& evaluator, bool isAnd)
{
	auto lhs = evaluator.getBool(op->getOperand(0));
	auto rhs = evaluator.getBool(op->getOperand(1));
	if (mlir::failed(lhs) or mlir::failed(rhs))
		return mlir::failure();
	bool result = isAnd ? *lhs and *rhs : *lhs or *rhs;
	evaluator.setValue(
			op->getResult(0), mlir::BoolAttr::get(op->getContext(), result));
	return mlir::success();
}

mlir::LogicalResult AndOp::evaluate(CompileTimeEvaluator& evaluator)
{
	return evaluateBinary(getOperation(), evaluator, true);
}

mlir::LogicalResult OrOp::evaluate(CompileTimeEvaluator& evaluator)
{
	return evaluateBinary(getOperation(), evaluator, false);
}

namespace
{
	enum class Arithmetic
	{
		add,
		sub,
		mul,
		div,
		reminder,
		less,
		lessEqual,
		greater,
		greaterEqual,
		equal,
		notEqual
	};

	bool isComparison(Arithmetic kind) { return kind >= Arithmetic::less; }

	mlir::FailureOr<mlir::Attribute> computeIntegers(
			mlir::Operation* op,
			Arithmetic kind,
			mlir::IntegerAttr lhsAttr,
			mlir::IntegerAttr rhsAttr)
	{
		auto* context = op->getContext();
		const auto& lhs = lhsAttr.getValue();
		const auto& rhs = rhsAttr.getValue();
		auto result = [&](const llvm::APInt& value) -> mlir::Attribute {
			return mlir::IntegerAttr::get(lhsAttr.getType(), value);
		};
		auto boolean = [&](bool value) -> mlir::Attribute {
			return mlir::BoolAttr::get(context, value);
		};
		if ((kind == Arithmetic::div or kind == Arithmetic::reminder) and
				rhs.isZero())
			return mlir::emitError(op->getLoc())
						 << "division by zero during compile time evaluation";

		switch (kind)
		{
			case Arithmetic::add:
				return result(lhs + rhs);
			case Arithmetic::sub:
				return result(lhs - rhs);
			case Arithmetic::mul:
				return result(lhs * rhs);
			case Arithmetic::div:
				return result(lhs.sdiv(rhs));
			case Arithmetic::reminder:
				return result(lhs.srem(rhs));
			case Arithmetic::less:
				return boolean(lhs.slt(rhs));
			case Arithmetic::lessEqual:
				return boolean(lhs.sle(rhs));
			case Arithmetic::greater:
				return boolean(lhs.sgt(rhs));
			case Arithmetic::greaterEqual:
				return boolean(lhs.sge(rhs));
			case Arithmetic::equal:
				return boolean(lhs == rhs);
			case Arithmetic::notEqual:
				return boolean(lhs != rhs);
		}
		llvm_unreachable("unhandled arithmetic operation");
	}

	mlir::FailureOr<mlir::Attribute> computeFloats(
			mlir::Operation* op,
			Arithmetic kind,
			mlir::FloatAttr lhsAttr,
			mlir::FloatAttr rhsAttr)
	{
		auto lhs = lhsAttr.getValue();
		const auto& rhs = rhsAttr.getValue();
		auto mode = llvm::APFloat::rmNearestTiesToEven;
		auto order = lhs.compare(rhs);
		auto boolean = [&](bool value) -> mlir::Attribute {
			return mlir::BoolAttr::get(op->getContext(), value);
		};
		switch (kind)
		{
			case Arithmetic::add:
				lhs.add(rhs, mode);
				break;
			case Arithmetic::sub:
				lhs.subtract(rhs, mode);
				break;
			case Arithmetic::mul:
				lhs.multiply(rhs, mode);
				break;
			case Arithmetic::div:
				lhs.divide(rhs, mode);
				break;
			case Arithmetic::reminder:
				lhs.mod(rhs);
				break;
			case Arithmetic::less:
				return boolean(order == llvm::APFloat::cmpLessThan);
			case Arithmetic::lessEqual:
				return boolean(
						order == llvm::APFloat::cmpLessThan or
						order == llvm::APFloat::cmpEqual);
			case Arithmetic::greater:
				return boolean(order == llvm::APFloat::cmpGreaterThan);
			case Arithmetic::greaterEqual:
				return boolean(
						order == llvm::APFloat::cmpGreaterThan or
						order == llvm::APFloat::cmpEqual);
			case Arithmetic::equal:
				return boolean(order == llvm::APFloat::cmpEqual);
			case Arithmetic::notEqual:
				return boolean(order != llvm::APFloat::cmpEqual);
		}
		return mlir::Attribute(mlir::FloatAttr::get(lhsAttr.getType(), lhs));
	}

	mlir::LogicalResult evaluateArithmetic(
			mlir::Operation* op, CompileTimeEvaluator& evaluator, Arithmetic kind)
	{
		auto lhs = evaluator.getAttribute(op->getOperand(0));
		if (mlir::failed(lhs))
			return mlir::failure();
		auto rhs = evaluator.getAttribute(op->getOperand(1));
		if (mlir::failed(rhs))
			return mlir::failure();

		mlir::FailureOr<mlir::Attribute> result = mlir::failure();
		auto lhsBool = mlir::dyn_cast<mlir::BoolAttr>(*lhs);
		auto rhsBool = mlir::dyn_cast<mlir::BoolAttr>(*rhs);
		auto lhsInt = mlir::dyn_cast<mlir::IntegerAttr>(*lhs);
		auto rhsInt = mlir::dyn_cast<mlir::IntegerAttr>(*rhs);
		auto lhsFloat = mlir::dyn_cast<mlir::FloatAttr>(*lhs);
		auto rhsFloat = mlir::dyn_cast<mlir::FloatAttr>(*rhs);
		auto lhsString = mlir::dyn_cast<mlir::StringAttr>(*lhs);
		auto rhsString = mlir::dyn_cast<mlir::StringAttr>(*rhs);
		if (lhsBool and rhsBool and
				(kind == Arithmetic::equal or kind == Arithmetic::notEqual))
			result = mlir::Attribute(mlir::BoolAttr::get(
					op->getContext(),
					(lhsBool == rhsBool) == (kind == Arithmetic::equal)));
		else if (
				lhsString and rhsString and
				(kind == Arithmetic::equal or kind == Arithmetic::notEqual))
			result = mlir::Attribute(mlir::BoolAttr::get(
					op->getContext(),
					(lhsString == rhsString) == (kind == Arithmetic::equal)));
		else if (
				not lhsBool and not rhsBool and lhsInt and rhsInt and
				lhsInt.getType() == rhsInt.getType())
			result = computeIntegers(op, kind, lhsInt, rhsInt);
		else if (lhsFloat and rhsFloat)
			result = computeFloats(op, kind, lhsFloat, rhsFloat);
		else
			return unsupported(op);

		if (mlir::failed(result))
			return mlir::failure();
		evaluator.setValue(op->getResult(0), *result);
		return mlir::success();
	}
}	 // namespace

#define RLC_EVALUATE_ARITHMETIC(Op, kind)                                      \
	mlir::LogicalResult Op::evaluate(CompileTimeEvaluator& evaluator)            \
	{                                                                            \
		return evaluateArithmetic(getOperation(), evaluator, Arithmetic::kind);    \
	}

RLC_EVALUATE_ARITHMETIC(AddOp, add)
RLC_EVALUATE_ARITHMETIC(SubOp, sub)
RLC_EVALUATE_ARITHMETIC(MultOp, mul)
RLC_EVALUATE_ARITHMETIC(DivOp, div)
RLC_EVALUATE_ARITHMETIC(ReminderOp, reminder)
RLC_EVALUATE_ARITHMETIC(LessOp, less)
RLC_EVALUATE_ARITHMETIC(LessEqualOp, lessEqual)
RLC_EVALUATE_ARITHMETIC(GreaterOp, greater)
RLC_EVALUATE_ARITHMETIC(GreaterEqualOp, greaterEqual)
RLC_EVALUATE_ARITHMETIC(EqualOp, equal)
RLC_EVALUATE_ARITHMETIC(NotEqualOp, notEqual)
#undef RLC_EVALUATE_ARITHMETIC

mlir::LogicalResult MinusOp::evaluate(CompileTimeEvaluator& evaluator)
{
	auto operand = evaluator.getAttribute(getLhs());
	if (mlir::failed(operand))
		return mlir::failure();
	mlir::Attribute attr;
	if (auto integer = mlir::dyn_cast<mlir::IntegerAttr>(*operand);
			integer and not mlir::isa<mlir::BoolAttr>(*operand))
		attr = mlir::IntegerAttr::get(integer.getType(), -integer.getValue());
	else if (auto real = mlir::dyn_cast<mlir::FloatAttr>(*operand))
		attr = mlir::FloatAttr::get(real.getType(), -real.getValue());
	else
		return unsupported(getOperation());
	evaluator.setValue(getResult(), attr);
	return mlir::success();
}

// the right hand side is evaluated only if the left one does not decide the
// result already.
static mlir::LogicalResult evaluateShortCircuiting(
		mlir::Operation* op,
		mlir::Region& lhs,
		mlir::Region& rhs,
		CompileTimeEvaluator& evaluator,
		bool decidingValue)
{
	auto result = evaluator.runCondition(lhs);
	if (mlir::succeeded(result) and *result != decidingValue)
		result = evaluator.runCondition(rhs);
	if (mlir::failed(result))
		return mlir::failure();
	evaluator.setValue(
			op->getResult(0), mlir::BoolAttr::get(op->getContext(), *result));
	return mlir::success();
}

mlir::LogicalResult ShortCircuitingAnd::evaluate(
		CompileTimeEvaluator& evaluator)
{
	return evaluateShortCircuiting(
			getOperation(), getLhs(), getRhs(), evaluator, false);
}

mlir::LogicalResult ShortCircuitingOr::evaluate(CompileTimeEvaluator& evaluator)
{
	return evaluateShortCircuiting(
			getOperation(), getLhs(), getRhs(), evaluator, true);
}

// entry points

llvm::SmallVector<mlir::Operation*, 4> mlir::rlc::nonCompileTimeOperations(
		mlir::ModuleOp module)
{
	llvm::SmallVector<mlir::Operation*, 4> operations;
	for (auto& op : module.getBody()->getOperations())
		if (not mlir::isa<CompileTimeFunctionOp>(op))
			operations.push_back(&op);
	return operations;
}

CompileTimeFunctionOp mlir::rlc::lookUpCompileTimeFunction(
		mlir::ModuleOp module, llvm::StringRef name)
{
	for (auto fun : module.getOps<CompileTimeFunctionOp>())
		if (fun.getUnmangledName() == name)
			return fun;
	return nullptr;
}

bool mlir::rlc::isCompileTimeList(mlir::Type type)
{
	auto array = mlir::dyn_cast<ArrayType>(type);
	if (not array)
		return false;
	auto size = mlir::dyn_cast<TemplateParameterType>(array.getSize());
	return size and size.getIsIntLiteral() and size.getName() == "size";
}

static bool isCompileTimeKind(
		mlir::Type kind, llvm::SmallPtrSetImpl<mlir::Type>& visiting)
{
	if (auto integer = mlir::dyn_cast<IntegerType>(kind))
		return integer.getSize() == 64;
	if (mlir::isa<TypeType, BoolType, FloatType, StringLiteralType>(kind))
		return true;
	auto cls = mlir::dyn_cast<ClassType>(kind);
	// a class that contains itself cannot be built
	if (cls == nullptr or not visiting.insert(cls).second)
		return false;
	bool result = llvm::all_of(cls.getMembers(), [&](ClassFieldAttr member) {
		return isCompileTimeKind(member.getType(), visiting);
	});
	visiting.erase(cls);
	return result;
}

bool mlir::rlc::isCompileTimeKind(mlir::Type kind)
{
	llvm::SmallPtrSet<mlir::Type, 4> visiting;
	return ::isCompileTimeKind(kind, visiting);
}

static bool isCompileTimeOnlyType(
		mlir::Type type, llvm::SmallPtrSetImpl<mlir::Type>& visited)
{
	if (not visited.insert(type).second)
		return false;
	if (mlir::isa<TypeType>(type))
		return true;
	if (auto cls = mlir::dyn_cast<ClassType>(type))
	{
		for (auto member : cls.getMembers())
			if (isCompileTimeOnlyType(member.getType(), visited))
				return true;
		for (auto parameter : cls.getExplicitTemplateParameters())
			if (isCompileTimeOnlyType(parameter, visited))
				return true;
		return false;
	}
	bool found = false;
	type.walkImmediateSubElements(
			[](mlir::Attribute) {},
			[&](mlir::Type sub) {
				found = found or isCompileTimeOnlyType(sub, visited);
			});
	return found;
}

bool mlir::rlc::isCompileTimeOnlyType(mlir::Type type)
{
	llvm::SmallPtrSet<mlir::Type, 8> visited;
	return ::isCompileTimeOnlyType(type, visited);
}

mlir::FunctionType mlir::rlc::compileTimeBuiltinSignature(
		mlir::MLIRContext* context, llvm::StringRef name)
{
	auto type = TypeType::get(context);
	// the length of a list is only known once it is evaluated
	auto list = [&](mlir::Type element) -> mlir::Type {
		return ArrayType::get(
				context,
				element,
				TemplateParameterType::get(context, "size", nullptr, true));
	};
	mlir::Type result;
	if (name == "field_types" or name == "alternative_types")
		result = list(type);
	else if (name == "field_names")
		result = list(StringLiteralType::get(context));
	else if (
			name == "field_count" or name == "array_size" or
			name == "alternative_count")
		result = IntegerType::getInt64(context);
	else if (name == "type_name")
		result = StringLiteralType::get(context);
	else if (name == "is_class" or name == "is_alternative" or name == "is_array")
		result = BoolType::get(context);
	else if (name == "element_type")
		result = type;
	else
		return nullptr;
	return mlir::FunctionType::get(context, { type }, { result });
}

bool mlir::rlc::isCompileTimeBuiltin(mlir::ModuleOp module, llvm::StringRef name)
{
	if (compileTimeBuiltinSignature(module.getContext(), name) == nullptr)
		return false;
	// a function of the program with the same name hides the builtin
	if (lookUpCompileTimeFunction(module, name) != nullptr)
		return false;
	for (auto fun : module.getOps<FunctionOp>())
		if (fun.getUnmangledName() == name)
			return false;
	return true;
}

mlir::FunctionType mlir::rlc::lookUpCompileTimeSignature(
		mlir::ModuleOp module, llvm::StringRef name)
{
	if (auto fun = lookUpCompileTimeFunction(module, name))
		return fun.getFunctionType();
	if (isCompileTimeBuiltin(module, name))
		return compileTimeBuiltinSignature(module.getContext(), name);
	return nullptr;
}

static mlir::Attribute evaluateBuiltin(
		mlir::ModuleOp module,
		llvm::StringRef name,
		llvm::ArrayRef<mlir::Attribute> arguments,
		mlir::Location callLocation)
{
	auto* context = module.getContext();
	auto typeAttr = arguments.size() == 1
											? mlir::dyn_cast<mlir::TypeAttr>(arguments.front())
											: nullptr;
	if (typeAttr == nullptr)
	{
		mlir::emitError(callLocation)
				<< name << " expects one argument, which must be a type";
		return nullptr;
	}
	auto type = typeAttr.getValue();
	if (name == "type_name")
		return mlir::StringAttr::get(context, prettyType(type));
	if (name == "is_class")
		return mlir::BoolAttr::get(context, mlir::isa<ClassType>(type));
	if (name == "is_alternative")
		return mlir::BoolAttr::get(context, mlir::isa<AlternativeType>(type));
	if (name == "is_array")
		return mlir::BoolAttr::get(context, mlir::isa<ArrayType>(type));

	auto wrongKind = [&](llvm::StringRef kind) -> mlir::Attribute {
		mlir::emitError(callLocation)
				<< name << " requires " << withArticle(kind) << ", but "
				<< prettyType(type) << " is not " << withArticle(kind);
		return nullptr;
	};

	if (name == "array_size" or name == "element_type")
	{
		auto array = mlir::dyn_cast<ArrayType>(type);
		if (array == nullptr)
			return wrongKind("array");
		if (name == "element_type")
			return mlir::TypeAttr::get(array.getUnderlying());
		return mlir::IntegerAttr::get(
				mlir::IntegerType::get(context, 64), array.getArraySize());
	}

	if (name == "alternative_types" or name == "alternative_count")
	{
		auto alternative = mlir::dyn_cast<AlternativeType>(type);
		if (alternative == nullptr)
			return wrongKind("alternative");
		if (name == "alternative_count")
			return mlir::IntegerAttr::get(
					mlir::IntegerType::get(context, 64),
					alternative.getUnderlying().size());
		llvm::SmallVector<mlir::Attribute, 4> elements;
		for (auto member : alternative.getUnderlying())
			elements.push_back(mlir::TypeAttr::get(member));
		return mlir::ArrayAttr::get(context, elements);
	}

	auto cls = mlir::dyn_cast<ClassType>(type);
	if (cls == nullptr)
		return wrongKind("class");

	auto members = cls.getMembers();
	if (name == "field_count")
		return mlir::IntegerAttr::get(
				mlir::IntegerType::get(context, 64), members.size());

	llvm::SmallVector<mlir::Attribute, 4> elements;
	for (auto member : members)
		if (name == "field_names")
			elements.push_back(mlir::StringAttr::get(context, member.getName()));
		else
			elements.push_back(mlir::TypeAttr::get(member.getType()));
	return mlir::ArrayAttr::get(context, elements);
}

mlir::FailureOr<CtValue> mlir::rlc::evaluateCompileTimeCall(
		mlir::ModuleOp module,
		llvm::StringRef name,
		llvm::ArrayRef<CtValue*> arguments,
		mlir::Location callLocation)
{
	llvm::SmallVector<CtValue, 2> values;
	for (auto* argument : arguments)
		values.push_back(*argument);

	auto fun = lookUpCompileTimeFunction(module, name);
	if (fun == nullptr and isCompileTimeBuiltin(module, name))
	{
		llvm::SmallVector<mlir::Attribute, 2> attributes;
		for (auto& value : values)
			attributes.push_back(value.getAttribute());
		auto result = evaluateBuiltin(module, name, attributes, callLocation);
		if (result == nullptr)
			return mlir::failure();
		return CtValue(result);
	}
	if (fun == nullptr)
		return mlir::emitError(
				callLocation, "No known compile time function named " + name);

	if (not fun.getTypeChecked())
		return mlir::emitError(
				callLocation,
				"compile time function " + name +
						" cannot be called here yet: calls are supported in the signatures "
						"and bodies of functions, not in class fields or global type "
						"aliases");

	auto parameterKinds = fun.getFunctionType().getInputs();
	if (parameterKinds.size() != arguments.size())
		return mlir::emitError(callLocation)
					 << "compile time function " << name << " expects "
					 << parameterKinds.size() << " arguments, but " << arguments.size()
					 << " were provided";

	for (auto [index, argument, kind] : llvm::enumerate(values, parameterKinds))
	{
		if (matchesKind(argument, kind))
			continue;
		return mlir::emitError(callLocation)
					 << "argument " << index + 1 << " of compile time function " << name
					 << " must be " << kindName(kind);
	}

	if (evaluationDepth >= maxEvaluationDepth)
		return mlir::emitError(callLocation)
					 << "evaluation of " << prettyCall(name, values)
					 << " exceeded the maximum depth of " << maxEvaluationDepth
					 << " nested compile time calls";

	evaluationDepth++;
	auto result =
			CompileTimeEvaluator(module, fun, arguments, callLocation).run();
	evaluationDepth--;

	// errors of nested calls point inside the compile time functions, the
	// outermost call says which evaluation they belong to. The arguments are
	// printed as they were when the call started.
	if (mlir::failed(result) and evaluationDepth == 0)
		mlir::emitRemark(callLocation)
				<< "while evaluating " << prettyCall(name, values);
	return result;
}

mlir::Attribute mlir::rlc::evaluateCompileTimeCall(
		mlir::ModuleOp module,
		llvm::StringRef name,
		llvm::ArrayRef<mlir::Attribute> arguments,
		mlir::Location callLocation)
{
	CtSessionScope session;
	llvm::SmallVector<CtValue*, 2> slots;
	for (auto argument : arguments)
		slots.push_back(session.get().newSlot(argument));
	auto result = evaluateCompileTimeCall(module, name, slots, callLocation);
	if (mlir::failed(result))
		return nullptr;
	if (auto* object = result->getObject())
	{
		mlir::emitError(callLocation)
				<< "compile time function " << name << " returns an instance of "
				<< prettyType(object->type)
				<< ", which can only be used in compile time functions";
		return nullptr;
	}
	if (not result->isAssigned())
	{
		mlir::emitError(callLocation)
				<< "compile time function " << name
				<< " returns nothing, it can only be called inside compile time "
					 "functions";
		return nullptr;
	}
	return result->getAttribute();
}

mlir::Type mlir::rlc::evaluateCompileTimeTypeCall(
		mlir::ModuleOp module,
		llvm::StringRef name,
		llvm::ArrayRef<mlir::Type> arguments,
		mlir::Location callLocation)
{
	auto fun = lookUpCompileTimeFunction(module, name);
	llvm::SmallVector<mlir::Attribute, 2> attributes;
	for (auto [index, argument] : llvm::enumerate(arguments))
	{
		// integer literals written in a type, as in grid(Int, 3), are passed to
		// Int parameters as values.
		auto literal = mlir::dyn_cast<IntegerLiteralType>(argument);
		bool toInteger =
				literal and fun != nullptr and
				index < fun.getFunctionType().getNumInputs() and
				mlir::isa<IntegerType>(fun.getFunctionType().getInput(index));
		if (toInteger)
			attributes.push_back(mlir::IntegerAttr::get(
					mlir::IntegerType::get(module.getContext(), 64), literal.getValue()));
		else
			attributes.push_back(mlir::TypeAttr::get(argument));
	}

	auto result = evaluateCompileTimeCall(module, name, attributes, callLocation);
	if (result == nullptr)
		return nullptr;
	if (auto type = mlir::dyn_cast<mlir::TypeAttr>(result))
		return type.getValue();
	mlir::emitError(callLocation)
			<< "compile time function " << name
			<< " returns a value, it cannot be used where a type is expected";
	return nullptr;
}

mlir::FailureOr<mlir::Attribute> CompileTimeEvaluator::evaluateExpression(
		mlir::Value value)
{
	if (auto* slot = lookUpSlot(value); slot != nullptr and slot->isAssigned())
		if (slot->getAttribute() != nullptr)
			return slot->getAttribute();
	auto* op = value.getDefiningOp();
	if (op == nullptr)
		return getAttribute(value);
	auto evaluable = mlir::dyn_cast<CompileTimeEvaluable>(op);
	if (not evaluable or not evaluable.isCompileTimeEvaluable())
		return unknownValue(value);
	// variables of ordinary functions can be changed after their declaration,
	// their values are known only at run time
	if (mlir::isa<DeclarationStatement, ConstructOp>(op))
		return unknownValue(value);
	for (auto operand : op->getOperands())
	{
		current = op;
		if (mlir::failed(evaluateExpression(operand)))
			return mlir::failure();
	}
	current = op;
	if (mlir::failed(evaluable.evaluate(*this)))
		return mlir::failure();
	if (mlir::isa<TypeExpressionOp>(op))
		return mlir::Attribute(mlir::TypeAttr::get(value.getType()));
	return getAttribute(value);
}

mlir::Type mlir::rlc::removeCompileTimeShugar(mlir::Type type)
{
	return type.replace([](mlir::Type sub) -> ReplaceResult {
		if (auto alias = mlir::dyn_cast<AliasType>(sub))
			return std::pair{ removeCompileTimeShugar(alias.getUnderlying()),
												mlir::WalkResult::skip() };
		if (auto call = mlir::dyn_cast<TypeCallType>(sub);
				call and call.getResult() != nullptr)
			return std::pair{ removeCompileTimeShugar(call.getResult()),
												mlir::WalkResult::skip() };
		return std::nullopt;
	});
}

mlir::Operation* mlir::rlc::findNonEvaluableOperation(CompileTimeFunctionOp fun)
{
	mlir::Operation* found = nullptr;
	fun.getBody().walk([&](mlir::Operation* op) {
		auto evaluable = mlir::dyn_cast<CompileTimeEvaluable>(op);
		if (evaluable and evaluable.isCompileTimeEvaluable())
			return mlir::WalkResult::advance();
		found = op;
		return mlir::WalkResult::interrupt();
	});
	return found;
}

std::string mlir::rlc::withArticle(llvm::StringRef name)
{
	bool vowel =
			not name.empty() and llvm::StringRef("aeiouAEIOU").contains(name.front());
	return (vowel ? "an " : "a ") + name.str();
}

void mlir::rlc::replaceWithConstant(CompileTimeCallOp call)
{
	mlir::OpBuilder builder(call);
	mlir::Value replacement;
	auto value = call.getValueAttr();
	if (auto boolean = mlir::dyn_cast<mlir::BoolAttr>(value))
		replacement = builder.create<Constant>(call.getLoc(), boolean.getValue());
	else if (auto integer = mlir::dyn_cast<mlir::IntegerAttr>(value))
		replacement = builder.create<Constant>(
				call.getLoc(), static_cast<std::int64_t>(integer.getInt()));
	else if (auto real = mlir::dyn_cast<mlir::FloatAttr>(value))
		replacement =
				builder.create<Constant>(call.getLoc(), real.getValueAsDouble());
	else
		replacement = builder.create<StringLiteralOp>(
				call.getLoc(), mlir::cast<mlir::StringAttr>(value).getValue());
	call.getResult().replaceAllUsesWith(replacement);
	call.erase();
}

mlir::LogicalResult mlir::rlc::evaluateCompileTimeConstructs(
		mlir::Operation* root)
{
	auto module = root->getParentOfType<mlir::ModuleOp>();
	bool failed = false;

	mlir::AttrTypeReplacer replacer;
	replacer.addReplacement([&](TypeCallType call) -> std::optional<mlir::Type> {
		if (failed or call.getResult() != nullptr)
			return std::nullopt;
		CompileTimeEvaluator evaluator(module, root->getLoc());
		auto result = evaluator.instantiate(call, root->getLoc());
		if (mlir::failed(result))
		{
			failed = true;
			return std::nullopt;
		}
		return *result;
	});
	replacer.recursivelyReplaceElementsIn(root, true, true, true);
	if (failed)
		return mlir::failure();

	llvm::SmallVector<StaticPrintOp, 2> prints;
	root->walk([&](StaticPrintOp print) { prints.push_back(print); });
	for (auto print : prints)
	{
		CompileTimeEvaluator evaluator(module, print.getLoc());
		if (mlir::failed(print.evaluate(evaluator)))
			return mlir::failure();
		print.erase();
	}

	llvm::SmallVector<CompileTimeCallOp, 2> calls;
	root->walk([&](CompileTimeCallOp call) { calls.push_back(call); });
	for (auto call : calls)
	{
		if (call.getValueAttr())
			continue;
		CompileTimeEvaluator evaluator(module, call.getLoc());
		auto value = evaluator.evaluateExpression(call.getResult());
		if (mlir::failed(value))
			return mlir::failure();
		call.setValueAttr(*value);
	}
	for (auto call : calls)
		replaceWithConstant(call);

	llvm::SmallVector<TypeExpressionOp, 2> typeExpressions;
	root->walk([&](TypeExpressionOp expression) {
		typeExpressions.push_back(expression);
	});
	for (auto expression : typeExpressions)
		expression.erase();
	return mlir::success();
}
