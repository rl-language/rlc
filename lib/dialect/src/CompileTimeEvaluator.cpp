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
#include "rlc/dialect/TypeRequirements.hpp"
#include "rlc/dialect/CompileTimeEvaluator.hpp"

#include <cmath>

#include "TemplateArguments.hpp"
#include "llvm/Support/MathExtras.h"
#include "mlir/IR/AttrTypeSubElements.h"
#include "mlir/IR/Diagnostics.h"
#include "rlc/dialect/Lifetimes.hpp"
#include "FunctionReferences.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Paths.hpp"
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

	std::string prettyReal(double value)
	{
		llvm::SmallString<16> text;
		llvm::APFloat(value).toString(text);
		// keep floats distinguishable from integers
		if (llvm::StringRef(text).find_first_of(".eEni") == llvm::StringRef::npos)
			text.append(".0");
		return text.str().str();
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
			return prettyReal(real.getValueAsDouble());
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
		using Kind = CtValue::Kind;
		if (auto* composite = value.getComposite())
			return composite->type == kind;
		if (mlir::isa<TypeType>(kind))
			return mlir::isa_and_nonnull<mlir::TypeAttr>(value.getAttribute());
		if (mlir::isa<BoolType>(kind))
			return value.getKind() == Kind::boolean;
		if (auto integer = mlir::dyn_cast<IntegerType>(kind))
			return value.getKind() == Kind::integer and
						 value.getWidth() == integer.getSize();
		if (mlir::isa<FloatType>(kind))
			return value.getKind() == Kind::real;
		if (mlir::isa<StringLiteralType>(kind))
			return mlir::isa_and_nonnull<mlir::StringAttr>(value.getAttribute());
		return false;
	}

	// value truncated to width bits and sign extended
	int64_t wrapInteger(uint64_t value, unsigned width)
	{
		if (width == 0 or width >= 64)
			return static_cast<int64_t>(value);
		return llvm::SignExtend64(value, width);
	}
}	 // namespace

// values

CtValue::CtValue(mlir::Attribute value)
{
	if (value == nullptr)
		return;
	if (auto boolean = mlir::dyn_cast<mlir::BoolAttr>(value))
	{
		kind = Kind::boolean;
		integerValue = boolean.getValue();
		return;
	}
	if (auto integer = mlir::dyn_cast<mlir::IntegerAttr>(value))
	{
		kind = Kind::integer;
		width = 64;
		if (auto type = mlir::dyn_cast<mlir::IntegerType>(integer.getType()))
			width = type.getWidth();
		integerValue = wrapInteger(integer.getValue().getZExtValue(), width);
		return;
	}
	if (auto real = mlir::dyn_cast<mlir::FloatAttr>(value))
	{
		kind = Kind::real;
		realValue = real.getValueAsDouble();
		return;
	}
	kind = Kind::attribute;
	attribute = value;
}

CtValue::CtValue(const CtValue& other)
		: origin(other.origin),
			kind(other.kind),
			width(other.width),
			integerValue(other.integerValue),
			realValue(other.realValue),
			attribute(other.attribute),
			functionValue(other.functionValue),
			pointerValue(other.pointerValue),
			actionMemberIndex(other.actionMemberIndex)
{
	if (other.compositeValue != nullptr)
		compositeValue = std::make_unique<CtComposite>(*other.compositeValue);
}

CtValue& CtValue::operator=(const CtValue& other)
{
	if (this == &other)
		return *this;
	// other may be part of the composite this value owns
	CtValue copy(other);
	*this = std::move(copy);
	return *this;
}

CtValue::~CtValue() = default;

CtValue CtValue::uninitialized()
{
	CtValue value;
	value.kind = Kind::uninitialized;
	return value;
}

CtValue CtValue::boolean(bool content)
{
	CtValue value;
	value.kind = Kind::boolean;
	value.integerValue = content;
	return value;
}

CtValue CtValue::integer(int64_t content, unsigned width)
{
	CtValue value;
	value.kind = Kind::integer;
	value.width = width;
	value.integerValue = wrapInteger(static_cast<uint64_t>(content), width);
	return value;
}

CtValue CtValue::real(double content)
{
	CtValue value;
	value.kind = Kind::real;
	value.realValue = content;
	return value;
}

CtValue CtValue::function(mlir::Operation* function)
{
	CtValue value;
	value.kind = Kind::function;
	value.functionValue = function;
	return value;
}

CtValue CtValue::function(
		mlir::Operation* function, TemplateInstance instance)
{
	auto value = CtValue::function(function);
	if (not instance)
		return value;
	// the signature, and then the arguments
	llvm::SmallVector<mlir::Attribute, 4> types{ mlir::TypeAttr::get(
			instance.signature) };
	for (auto type : instance.arguments)
		types.push_back(mlir::TypeAttr::get(type));
	value.attribute =
			mlir::ArrayAttr::get(instance.signature.getContext(), types);
	return value;
}

TemplateInstance CtValue::getInstance() const
{
	TemplateInstance instance;
	if (kind != Kind::function or attribute == nullptr)
		return instance;
	auto types = llvm::to_vector(
			mlir::cast<mlir::ArrayAttr>(attribute).getAsValueRange<mlir::TypeAttr>());
	instance.signature = mlir::cast<mlir::FunctionType>(types.front());
	llvm::append_range(instance.arguments, llvm::drop_begin(types));
	return instance;
}

CtValue CtValue::actionMember(mlir::Operation* action, int64_t member)
{
	auto value = CtValue::function(action);
	value.actionMemberIndex = member;
	return value;
}

CtValue CtValue::asPrecondition() const
{
	auto value = *this;
	value.integerValue = 1;
	return value;
}

CtValue CtValue::pointer(CtHeapBlock* block)
{
	CtValue value;
	value.kind = Kind::pointer;
	value.pointerValue = block;
	return value;
}

CtValue CtValue::composite(std::unique_ptr<CtComposite> composite)
{
	CtValue value;
	value.kind = Kind::composite;
	value.compositeValue = std::move(composite);
	return value;
}

mlir::Attribute CtValue::toAttribute(mlir::MLIRContext* context) const
{
	switch (kind)
	{
		case Kind::boolean:
			return mlir::BoolAttr::get(context, getBool());
		case Kind::integer:
			return mlir::IntegerAttr::get(
					mlir::IntegerType::get(context, width), integerValue);
		case Kind::real:
			return mlir::FloatAttr::get(mlir::Float64Type::get(context), realValue);
		case Kind::attribute:
			return attribute;
		default:
			return nullptr;
	}
}

std::string mlir::rlc::prettyValue(const CtValue& value, bool quoted)
{
	using Kind = CtValue::Kind;
	switch (value.getKind())
	{
		case Kind::unassigned:
			return "unassigned";
		case Kind::uninitialized:
			return "uninitialized";
		case Kind::boolean:
			return value.getBool() ? "true" : "false";
		case Kind::integer:
			return std::to_string(value.getInt());
		case Kind::real:
			return prettyReal(value.getReal());
		case Kind::function:
			if (auto fun = mlir::dyn_cast<FunctionOp>(value.getFunction()))
				return fun.getUnmangledName().str();
			return "function";
		case Kind::pointer:
			return value.getPointer() == nullptr ? "null" : "pointer";
		case Kind::attribute:
			if (quoted and mlir::isa<mlir::StringAttr>(value.getAttribute()))
				return "\"" + prettyAttribute(value.getAttribute()) + "\"";
			return prettyAttribute(value.getAttribute());
		case Kind::composite:
			break;
	}

	auto* composite = value.getComposite();
	if (mlir::isa<AlternativeType>(composite->type))
		return prettyValue(composite->fields[composite->active], quoted);
	if (auto cls = mlir::dyn_cast<ClassType>(composite->type))
	{
		std::string text = prettyType(cls) + "{";
		for (auto [index, member, field] :
				 llvm::enumerate(cls.getMembers(), composite->fields))
		{
			if (index != 0)
				text += ", ";
			text += member.getName().str() + ": " + prettyValue(field, true);
		}
		return text + "}";
	}
	std::string text = "[";
	for (auto [index, field] : llvm::enumerate(composite->fields))
	{
		if (index != 0)
			text += ", ";
		text += prettyValue(field, true);
	}
	return text + "]";
}

namespace
{
	thread_local CtSession* currentSession = nullptr;
	thread_local const FunctionNamesScope* currentNames = nullptr;
	thread_local const ModuleBuilderScope* currentBuilder = nullptr;
}

FunctionNamesScope::FunctionNamesScope(mlir::ModuleOp module)
		: module(module), outer(currentNames)
{
	for (auto& op : module.getBody()->getOperations())
	{
		if (auto fun = mlir::dyn_cast<CompileTimeFunctionOp>(op))
			compileTime[fun.getUnmangledName()].push_back(fun);
		else if (auto fun = mlir::dyn_cast<FunctionOp>(op))
			functions.insert(fun.getUnmangledName());
	}
	currentNames = this;
}

FunctionNamesScope::~FunctionNamesScope() { currentNames = outer; }

const FunctionNamesScope* FunctionNamesScope::of(mlir::ModuleOp module)
{
	if (currentNames != nullptr and currentNames->module == module)
		return currentNames;
	return nullptr;
}

ModuleBuilderScope::ModuleBuilderScope(
		mlir::ModuleOp module, ModuleBuilder& builder)
		: module(module), builder(builder), outer(currentBuilder)
{
	currentBuilder = this;
}

ModuleBuilderScope::~ModuleBuilderScope() { currentBuilder = outer; }

ModuleBuilder* ModuleBuilderScope::of(mlir::ModuleOp module)
{
	if (currentBuilder != nullptr and currentBuilder->module == module)
		return &currentBuilder->builder;
	return nullptr;
}

CtSessionScope::CtSessionScope(CtSession::Mode mode)
{
	if (currentSession == nullptr)
	{
		owned = std::make_unique<CtSession>(mode);
		currentSession = owned.get();
	}
	session = currentSession;
}

CtSessionScope::~CtSessionScope()
{
	if (owned != nullptr)
		currentSession = nullptr;
}

void CtSession::assign(CtValue& slot, const CtValue& value)
{
	if (&slot == &value)
		return;
	auto* target = slot.getComposite();
	auto* source = value.getComposite();
	if (target != nullptr and source != nullptr and
			target->type == source->type and
			target->fields.size() == source->fields.size())
	{
		target->active = source->active;
		for (auto [field, sourceField] : llvm::zip(target->fields, source->fields))
			assign(field, sourceField);
		return;
	}
	slot = value;
}

ModuleBuilder& CtSession::getBuilder(mlir::ModuleOp module)
{
	if (auto* shared = ModuleBuilderScope::of(module))
		return *shared;
	if (builder == nullptr)
		builder = std::make_unique<ModuleBuilder>(module);
	return *builder;
}

TrivialCopyAnalysis& CtSession::getCopies(mlir::ModuleOp module)
{
	if (copies == nullptr)
		copies = std::make_unique<TrivialCopyAnalysis>(getBuilder(module));
	return *copies;
}

const CtSession::LifetimeEnds& CtSession::getLifetimeEnds(
		mlir::ModuleOp module, mlir::Operation* function)
{
	auto& ends = lifetimeEnds[function];
	if (ends != nullptr)
		return *ends;
	ends = std::make_unique<LifetimeEnds>();
	LifetimeAnalysis analysis(
			function, getBuilder(module).getSymbolTable(), destructors);
	for (auto end : analysis.getEnds())
		(*ends)[end.point].push_back(end.value);
	return *ends;
}

CtSession::LifecycleFunction CtSession::lookUpLifecycleFunction(
		mlir::ModuleOp module, llvm::StringRef name, mlir::TypeRange arguments)
{
	auto signature = mlir::FunctionType::get(module.getContext(), arguments, {});
	auto key = std::make_pair(name.str(), signature.getAsOpaquePointer());
	if (auto found = lifecycleFunctions.find(key);
			found != lifecycleFunctions.end())
		return found->second;
	LifecycleFunction result;
	if (findLifecycleFunction(
					getBuilder(module).getSymbolTable(), name, arguments))
	{
		OverloadResolver resolver(getBuilder(module).getSymbolTable());
		auto [function, signature, templateArguments] = resolver.resolveInstance(
				mlir::UnknownLoc::get(module.getContext()), true, name, arguments);
		if (function != nullptr)
		{
			result.function = function.getDefiningOp();
			if (resolver.isTemplateFunction(function))
				result.instance = { signature, templateArguments };
		}
	}
	lifecycleFunctions[key] = result;
	return result;
}

CtHeapBlock* CtSession::allocate(mlir::Type elementType, int64_t count)
{
	auto block = std::make_unique<CtHeapBlock>();
	block->elementType = elementType;
	for (int64_t index = 0; index < count; index++)
		block->elements.push_back(makeUninitialized(elementType));
	blocks.push_back(std::move(block));
	return blocks.back().get();
}

CtValue* CtSession::getGlobal(mlir::Operation* global, bool& created)
{
	auto& slot = globals[global];
	created = slot == nullptr;
	if (created)
		slot = std::make_unique<CtValue>();
	return slot.get();
}

llvm::raw_ostream& CtSession::getOutput()
{
	return output != nullptr ? *output : llvm::outs();
}

// evaluator

mlir::Region& mlir::rlc::getFunctionBody(mlir::Operation* fun)
{
	if (auto compileTime = mlir::dyn_cast<CompileTimeFunctionOp>(fun))
		return compileTime.getBody();
	if (auto action = mlir::dyn_cast<ActionFunction>(fun))
		return action.getBody();
	return mlir::cast<FunctionOp>(fun).getBody();
}

static mlir::FunctionType getFunctionType(mlir::Operation* fun)
{
	if (auto compileTime = mlir::dyn_cast<CompileTimeFunctionOp>(fun))
		return compileTime.getFunctionType();
	if (auto action = mlir::dyn_cast<ActionFunction>(fun))
		return action.getMainActionType();
	return mlir::cast<FunctionOp>(fun).getFunctionType();
}

static llvm::StringRef getFunctionName(mlir::Operation* fun)
{
	if (auto compileTime = mlir::dyn_cast<CompileTimeFunctionOp>(fun))
		return compileTime.getUnmangledName();
	if (auto action = mlir::dyn_cast<ActionFunction>(fun))
		return action.getUnmangledName();
	return mlir::cast<FunctionOp>(fun).getUnmangledName();
}

CompileTimeEvaluator::CompileTimeEvaluator(
		mlir::ModuleOp module,
		mlir::Operation* fun,
		llvm::ArrayRef<CtValue*> arguments,
		mlir::Location callLocation)
		: module(module), fun(fun), callLocation(callLocation)
{
	for (auto [parameter, argument] :
			 llvm::zip(getFunctionBody(fun).front().getArguments(), arguments))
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
	if (mlir::failed(runRegion(getFunctionBody(fun))))
		return mlir::failure();
	if (returned.has_value())
		return std::move(*returned);
	if (returnedSlot != nullptr)
		return CtValue();
	// functions that return nothing can reach their end
	auto type = getFunctionType(fun);
	if (type.getNumResults() == 0 or mlir::isa<VoidType>(type.getResult(0)))
		return CtValue();
	mlir::emitError(
			callLocation,
			(isInterpreting() ? "function " : "compile time function ") +
					getFunctionName(fun) + " reached its end without returning");
	return mlir::failure();
}

void CompileTimeEvaluator::setInstance(TemplateInstance instance)
{
	if (not instance.arguments.empty())
	{
		for (auto [parameter, argument] : llvm::zip_equal(
						 mlir::cast<FunctionOp>(fun)
								 .getTemplateParameters()
								 .getAsValueRange<mlir::TypeAttr>(),
						 instance.arguments))
			substitutions.add(parameter, argument);
		return;
	}
	auto& session = getSession();
	std::pair<mlir::Type, mlir::Type> key(
			getFunctionType(fun), instance.signature);
	if (session.isInterpreting())
	{
		auto known = session.instances.find(key);
		if (known != session.instances.end())
		{
			substitutions = known->second;
			return;
		}
	}
	auto& table = session.getBuilder(module).getSymbolTable();
	OverloadResolver resolver(table);
	substitutions = resolver.deduceInstantiation(
			callLocation, getFunctionType(fun), instance.signature);
	if (session.isInterpreting())
		session.instances.try_emplace(key, substitutions);
}

mlir::FailureOr<bool> CompileTimeEvaluator::runPrecondition()
{
	auto function = mlir::dyn_cast<FunctionOp>(fun);
	if (not function or function.getPrecondition().empty())
		return true;
	auto& precondition = function.getPrecondition();
	for (auto [parameter, argument] : llvm::zip(
					 precondition.front().getArguments(),
					 getFunctionBody(fun).front().getArguments()))
		bind(parameter, lookUpSlot(argument));
	yielded.clear();
	if (mlir::failed(runRegion(precondition)))
		return mlir::failure();
	for (auto condition : llvm::SmallVector<mlir::Value, 1>(yielded))
	{
		auto value = getBool(condition);
		if (mlir::failed(value))
			return mlir::failure();
		if (not *value)
			return false;
	}
	return true;
}

mlir::LogicalResult CompileTimeEvaluator::runRegion(mlir::Region& region)
{
	if (region.empty())
		return mlir::success();
	return runBlockFrom(region.front(), region.front().begin());
}

mlir::LogicalResult CompileTimeEvaluator::runBlockFrom(
		mlir::Block& block, mlir::Block::iterator begin)
{
	for (auto op = begin; op != block.end(); op++)
	{
		if (returned.has_value() or returnedSlot != nullptr or suspended or
				jump != Jump::none)
			return mlir::success();
		if (mlir::failed(runOperation(*op)))
			return mlir::failure();
	}
	return mlir::success();
}

mlir::LogicalResult CompileTimeEvaluator::runOperation(mlir::Operation& op)
{
	current = &op;
	auto [found, added] =
			getSession().evaluables.try_emplace(op.getName(), nullptr);
	if (added)
		found->second = op.getName().getInterface<CompileTimeEvaluable>();
	using Concept = detail::CompileTimeEvaluableInterfaceTraits::Concept;
	if (auto* evaluable = static_cast<const Concept*>(found->second))
	{
		if (mlir::failed(evaluable->evaluate(evaluable, &op, *this)))
			return mlir::failure();
	}
	else
	{
		if (not isInterpreting())
			return unsupported(&op);
		if (mlir::failed(interpretOperation(&op, *this)))
			return mlir::failure();
	}
	if (not pendingEnds.empty() and mlir::failed(flushLifetimeEnds(&op)))
		return mlir::failure();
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

mlir::FailureOr<llvm::SmallVector<mlir::Value, 2>>
CompileTimeEvaluator::runExpressions(mlir::Region& region)
{
	yielded.clear();
	if (mlir::failed(runRegion(region)))
		return mlir::failure();
	return llvm::SmallVector<mlir::Value, 2>(yielded.begin(), yielded.end());
}

mlir::FailureOr<bool> CompileTimeEvaluator::runCondition(mlir::Region& region)
{
	auto value = runExpression(region);
	if (mlir::failed(value))
		return mlir::failure();
	auto result = getBool(*value);
	if (mlir::failed(result) or
			mlir::failed(flushLifetimeEnds(region.getParentOp())))
		return mlir::failure();
	return result;
}

mlir::FailureOr<std::string> CompileTimeEvaluator::print(
		mlir::Value value, mlir::Location location)
{
	if (auto* slot = lookUpSlot(value); slot != nullptr and slot->isAssigned())
		return prettyValue(*slot);

	auto argument = mlir::dyn_cast<mlir::BlockArgument>(value);
	if (fun != nullptr and argument != nullptr and
			argument.getOwner() == &getFunctionBody(fun).front())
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
	if (auto* slot = slots.lookup(value))
		return slot;
	if (not isInterpreting())
		return nullptr;
	// functions and globals are defined outside of the function being run
	auto* slot = interpretModuleValue(value, *this);
	if (slot != nullptr)
		slots[value] = slot;
	return slot;
}

mlir::FailureOr<CtValue*> CompileTimeEvaluator::getSlot(mlir::Value value)
{
	if (auto* slot = lookUpSlot(value))
		return slot;
	if (mlir::failed(unknownValue(value)))
		return mlir::failure();
	return mlir::failure();
}

CtValue* CompileTimeEvaluator::newSlot(CtValue initial)
{
	owned.push_back(std::move(initial));
	return &owned.back();
}

void CompileTimeEvaluator::bind(mlir::Value value, CtValue* slot)
{
	slots[value] = slot;
	if (not isInterpreting())
		registerPlaceholder(value, slot);
}

void CompileTimeEvaluator::setValue(mlir::Value value, CtValue result)
{
	if (auto* slot = slots.lookup(value))
	{
		*slot = std::move(result);
		return;
	}
	bind(value, newSlot(std::move(result)));
}

void CompileTimeEvaluator::assign(CtValue* slot, const CtValue& result)
{
	CtSession::assign(*slot, result);
}

void CompileTimeEvaluator::registerPlaceholder(mlir::Value value, CtValue* slot)
{
	// type parameters and locals holding types are used in type positions
	// through the placeholder that is their type
	if (auto placeholder = mlir::dyn_cast<TemplateParameterType>(value.getType());
			placeholder and not placeholder.isValueParameter())
	{
		placeholderSlots[placeholder] = slot;
		return;
	}

	if (auto declaration = value.getDefiningOp<DeclarationStatement>();
			declaration && isCompileTimeList(value.getType()) &&
			mlir::isa<TypeType>(
					mlir::cast<ArrayType>(value.getType()).getUnderlying()))
	{
		placeholderSlots[TemplateParameterType::get(
				value.getContext(), declaration.getSymName(), nullptr, mlir::Type(), true)] =
				slot;
		return;
	}
	// Int parameters and locals can be used as array sizes, as in T[n]
	auto integer = mlir::dyn_cast<IntegerType>(value.getType());
	if (not integer or integer.getSize() != 64)
		return;
	llvm::StringRef name;
	if (auto declaration = value.getDefiningOp<DeclarationStatement>())
		name = declaration.getSymName();
	else if (auto argument = mlir::dyn_cast<mlir::BlockArgument>(value);
					 argument and fun != nullptr and
					 mlir::isa<CompileTimeFunctionOp>(fun) and
					 argument.getOwner() == &getFunctionBody(fun).front())
		name = mlir::cast<CompileTimeFunctionOp>(fun)
							 .getArgNames()[argument.getArgNumber()];
	else
		return;
	placeholderSlots[TemplateParameterType::get(
			value.getContext(), name, nullptr, mlir::rlc::IntegerType::getInt64(value.getContext()))] = slot;
}

void CompileTimeEvaluator::refreshSubstitutions()
{
	for (auto [placeholder, slot] : placeholderSlots)
	{
		mlir::Type replacement;
		if (auto type =
						mlir::dyn_cast_or_null<mlir::TypeAttr>(slot->getAttribute()))
			replacement = type.getValue();
		else if (
				auto list =
						mlir::dyn_cast_or_null<mlir::ArrayAttr>(slot->getAttribute()))
		{
			llvm::SmallVector<mlir::Type> elements;
			for (auto element : list)
				elements.push_back(mlir::cast<mlir::TypeAttr>(element).getValue());
			replacement = TypePackType::get(placeholder.getContext(), elements);
		}
		else if (
				slot->getKind() == CtValue::Kind::integer and slot->getWidth() == 64)
			replacement =
					IntegerLiteralType::get(placeholder.getContext(), slot->getInt());
		if (replacement != nullptr and
				substitutions.lookup(placeholder) != replacement)
			substitutions.add(placeholder, replacement);
	}
}

mlir::FailureOr<CtValue*> CompileTimeEvaluator::getAssigned(mlir::Value value)
{
	if (auto* slot = lookUpSlot(value))
	{
		if (slot->isAssigned())
			return slot;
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
		return newSlot(CtValue(mlir::TypeAttr::get(*type)));
	}
	if (mlir::failed(unknownValue(value)))
		return mlir::failure();
	return mlir::failure();
}

mlir::FailureOr<CtValue> CompileTimeEvaluator::getValue(mlir::Value value)
{
	auto slot = getAssigned(value);
	if (mlir::failed(slot))
		return mlir::failure();
	return **slot;
}

mlir::FailureOr<CtValue*> CompileTimeEvaluator::getInitialized(
		mlir::Value value)
{
	auto slot = getAssigned(value);
	if (mlir::failed(slot))
		return mlir::failure();
	if ((*slot)->getKind() == CtValue::Kind::uninitialized)
	{
		mlir::emitError(currentLocation())
				<< "this value is used before it is initialized";
		return mlir::failure();
	}
	return slot;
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
	auto result = getInitialized(value);
	if (mlir::failed(result))
		return mlir::failure();
	if ((*result)->getKind() == CtValue::Kind::boolean)
		return (*result)->getBool();
	auto* op = value.getDefiningOp();
	return unsupported(op != nullptr ? op : fun);
}

mlir::FailureOr<mlir::Attribute> CompileTimeEvaluator::getAttribute(
		mlir::Value value)
{
	auto result = getAssigned(value);
	if (mlir::failed(result))
		return mlir::failure();
	if (auto* composite = (*result)->getComposite())
		return mlir::emitError(currentLocation())
					 << "an instance of " << prettyType(composite->type)
					 << " cannot be used here";
	auto attribute = (*result)->toAttribute(value.getContext());
	if (attribute == nullptr)
		return mlir::emitError(currentLocation())
					 << "this value is not known at compile time";
	return attribute;
}

mlir::LogicalResult CompileTimeEvaluator::unknownValue(mlir::Value value)
{
	mlir::Location location = callLocation;
	if (current != nullptr)
		location = current->getLoc();
	else if (auto* op = value.getDefiningOp())
		location = op->getLoc();
	if (isInterpreting())
		return mlir::emitError(location)
					 << "internal error: this value was not computed by the interpreter";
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
	bool remembers = getSession().isInterpreting();
	if (remembers)
		if (auto known = getSession().evaluatedTypes.lookup(type))
			return known;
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

		// Evaluate a dependent pattern once per element before the enclosing
		// class materializes its fields. Empty lists make no nested calls.
		if (auto expansion = mlir::dyn_cast<PackExpansionType>(sub))
		{
			// Materialize inline reflection lists before evaluating the
			// surrounding call once per element.
			auto pattern = expansion.getPattern().replace(
					[&](TypeCallType call) -> std::optional<mlir::Type> {
						auto name = call.getName();
						if (failed || !isTypeListBuiltin(module, name))
							return std::nullopt;
						llvm::SmallVector<mlir::Attribute> args;
						for (auto arg : call.getArguments())
						{
							auto value = evaluateCalls(arg, location);
							if (mlir::failed(value))
							{
								failed = true;
								return std::nullopt;
							}
							args.push_back(mlir::TypeAttr::get(*value));
						}
						auto list = mlir::dyn_cast_or_null<mlir::ArrayAttr>(
								evaluateCompileTimeCall(module, name, args, location));
						if (!list)
						{
							failed = true;
							return std::nullopt;
						}
						llvm::SmallVector<mlir::Type> types;
						for (auto item : list.getAsValueRange<mlir::TypeAttr>())
							types.push_back(item);
						return TypePackType::get(call.getContext(), types);
					});
			if (failed)
				return std::pair{ sub, mlir::WalkResult::skip() };
			TypePackType pack;
			bool multiple = false;
			pattern.walk([&](TypePackType found) {
				if (pack && pack != found)
					multiple = true;
				pack = found;
			});
			if (!pack || multiple)
			{
				mlir::emitError(location, "expansion requires one type pack");
				failed = true;
				return std::pair{ sub, mlir::WalkResult::skip() };
			}
			llvm::SmallVector<mlir::Type> elements;
			for (auto element : pack.getElements())
			{
				TypeSubstitution binding;
				binding.add(pack, element);
				auto evaluated = evaluateCalls(binding.apply(pattern), location);
				if (mlir::failed(evaluated))
				{
					failed = true;
					return std::pair{ sub, mlir::WalkResult::skip() };
				}
				elements.push_back(*evaluated);
			}
			return std::pair{ mlir::Type(
														TypePackType::get(sub.getContext(), elements)),
												mlir::WalkResult::skip() };
		}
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
	if (remembers)
		getSession().evaluatedTypes[type] = result;
	return result;
}

ValueTable& CompileTimeEvaluator::getSymbolTable()
{
	// building a table visits the whole module, so calls share one when they
	// can: the program being interpreted does not change
	if (getSession().isInterpreting() or ModuleBuilderScope::of(module))
		return getSession().getBuilder(module).getSymbolTable();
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

mlir::LogicalResult ExpressionStatement::evaluate(
		CompileTimeEvaluator& evaluator)
{
	return evaluator.runRegion(getBody());
}

// runs the body of an expression made of statements, a format string or an
// expression block, where the expression is. The result is the value the
// body declares and yields, which from here on is owned by the result, as
// the result of a call is.
static mlir::LogicalResult evaluateStatementsExpression(
		mlir::Operation* op, mlir::Region& body, CompileTimeEvaluator& evaluator)
{
	auto value = evaluator.runExpression(body);
	if (mlir::failed(value))
		return mlir::failure();
	if (evaluator.isInterpreting())
	{
		auto slot = evaluator.getSlot(*value);
		if (mlir::failed(slot))
			return mlir::failure();
		evaluator.bind(op->getResult(0), *slot);
		return mlir::success();
	}
	auto result = evaluator.getValue(*value);
	if (mlir::failed(result))
		return mlir::failure();
	evaluator.setValue(op->getResult(0), std::move(*result));
	return mlir::success();
}

mlir::LogicalResult FormatStringOp::evaluate(CompileTimeEvaluator& evaluator)
{
	return evaluateStatementsExpression(getOperation(), getBody(), evaluator);
}

mlir::LogicalResult ExpressionBlockOp::evaluate(CompileTimeEvaluator& evaluator)
{
	return evaluateStatementsExpression(getOperation(), getBody(), evaluator);
}

mlir::LogicalResult DeclarationStatement::evaluate(
		CompileTimeEvaluator& evaluator)
{
	auto value = evaluator.runExpression(getBody());
	if (mlir::failed(value))
		return mlir::failure();
	// when running a program, a variable is the storage its initializer
	// yields, as in the compiled code
	if (evaluator.isInterpreting())
	{
		auto slot = evaluator.getSlot(*value);
		if (mlir::failed(slot))
			return mlir::failure();
		// a frm variable lives in the frame of the action
		if (mlir::isa<FrameType>(getResult().getType()))
			return declareFrameVariable(*this, *slot, evaluator);
		evaluator.bind(getResult(), *slot);
		return mlir::success();
	}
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
	evaluator.setValue(getResult(), std::move(*result));
	return mlir::success();
}

// the value a variable declared without initializer starts with
static mlir::FailureOr<CtValue> defaultValue(
		CompileTimeEvaluator& evaluator, mlir::Type type, mlir::Location location)
{
	auto* context = type.getContext();
	if (auto integer = mlir::dyn_cast<IntegerType>(type))
		return CtValue::integer(0, integer.getSize());
	if (mlir::isa<BoolType>(type))
		return CtValue::boolean(false);
	if (mlir::isa<FloatType>(type))
		return CtValue::real(0);
	if (mlir::isa<StringLiteralType>(type))
		return CtValue(mlir::StringAttr::get(context, ""));
	// a type variable must be assigned before it is read
	if (mlir::isa<TypeType, TemplateParameterType>(type))
		return CtValue();
	if (auto cls = mlir::dyn_cast<ClassType>(type))
	{
		auto object = std::make_unique<CtComposite>();
		object->type = cls;
		for (auto member : cls.getMembers())
		{
			auto initial = defaultValue(evaluator, member.getType(), location);
			if (mlir::failed(initial))
				return mlir::failure();
			object->fields.push_back(std::move(*initial));
		}
		return CtValue::composite(std::move(object));
	}
	return mlir::emitError(location)
				 << "values of type " << prettyType(type)
				 << " cannot be created in compile time functions";
}

mlir::LogicalResult ConstructOp::evaluate(CompileTimeEvaluator& evaluator)
{
	if (evaluator.isInterpreting())
		return interpretOperation(getOperation(), evaluator);
	auto type = evaluator.instantiate(getResult().getType(), getLoc());
	if (mlir::failed(type))
		return mlir::failure();
	auto value = defaultValue(evaluator, *type, getLoc());
	if (mlir::failed(value))
		return mlir::failure();
	evaluator.setValue(getResult(), std::move(*value));
	return mlir::success();
}

mlir::LogicalResult ImplicitAssignOp::evaluate(CompileTimeEvaluator& evaluator)
{
	if (evaluator.isInterpreting())
		return interpretOperation(getOperation(), evaluator);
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
	auto maxLoopIterations = evaluator.getSession().maxLoopIterations;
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

// calls name(arguments), resolved for the types of the arguments in the
// current call, and returns the slot of the result
static mlir::FailureOr<CtValue*> callByName(
		CompileTimeEvaluator& evaluator,
		llvm::StringRef name,
		llvm::ArrayRef<CtValue*> arguments,
		mlir::TypeRange types,
		mlir::Location location)
{
	auto module = evaluator.getModule();
	OverloadResolver resolver(
			evaluator.getSession().getBuilder(module).getSymbolTable());
	auto [function, signature, templateArguments] =
			resolver.resolveInstance(location, true, name, types);
	if (function == nullptr or not function.getDefiningOp<FunctionOp>())
		return mlir::emitError(location)
					 << "could not find the function " << name << " to iterate";
	TemplateInstance instance;
	if (resolver.isTemplateFunction(function))
		instance = { signature, templateArguments };
	CtValue* returnedSlot = nullptr;
	auto result = callFunction(
			module,
			function.getDefiningOp(),
			arguments,
			location,
			&returnedSlot,
			instance);
	if (mlir::failed(result))
		return mlir::failure();
	if (returnedSlot != nullptr)
		return returnedSlot;
	return evaluator.newSlot(std::move(*result));
}

// iterates over a container, calling its size and get functions, as the
// compiled code does
static mlir::LogicalResult iterateContainer(
		ForLoopStatement loop, CompileTimeEvaluator& evaluator, mlir::Value range)
{
	auto container = evaluator.getSlot(range);
	if (mlir::failed(container))
		return mlir::failure();
	auto type = evaluator.instantiate(range.getType(), loop.getLoc());
	if (mlir::failed(type))
		return mlir::failure();
	auto integer = IntegerType::getInt64(loop.getContext());
	auto size =
			callByName(evaluator, "size", { *container }, { *type }, loop.getLoc());
	if (mlir::failed(size))
		return mlir::failure();
	int64_t count = (*size)->getInt();

	auto variable = *loop.getBody().front().getOps<ForLoopVarDeclOp>().begin();
	for (int64_t index = 0; index != count; index++)
	{
		auto* position = evaluator.newSlot(CtValue::integer(index, 64));
		auto element = callByName(
				evaluator,
				"get",
				{ *container, position },
				{ *type, integer },
				loop.getLoc());
		if (mlir::failed(element))
			return mlir::failure();
		evaluator.bind(variable.getResult(), *element);
		if (mlir::failed(evaluator.runRegion(loop.getBody())))
			return mlir::failure();
		if (evaluator.hasReturned())
			return mlir::success();
		if (evaluator.takeJump() == CompileTimeEvaluator::Jump::breakLoop)
			return mlir::success();
	}
	return mlir::success();
}

// iterates over a list returned by a reflection builtin, such as
// for F in field_types(T)
mlir::LogicalResult ForLoopStatement::evaluate(CompileTimeEvaluator& evaluator)
{
	auto range = evaluator.runExpression(getRangeExpression());
	if (mlir::failed(range))
		return mlir::failure();
	if (evaluator.isInterpreting() and not isCompileTimeList(range->getType()))
		return iterateContainer(*this, evaluator, *range);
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
	// the values that stop living here are destroyed by its yield
	if (evaluator.isInterpreting() and
			mlir::failed(evaluator.runRegion(getRegion())))
		return mlir::failure();
	evaluator.setJump(CompileTimeEvaluator::Jump::breakLoop);
	return mlir::success();
}

mlir::LogicalResult ContinueStatement::evaluate(CompileTimeEvaluator& evaluator)
{
	// the values that stop living here are destroyed by its yield
	if (evaluator.isInterpreting() and
			mlir::failed(evaluator.runRegion(getRegion())))
		return mlir::failure();
	evaluator.setJump(CompileTimeEvaluator::Jump::continueLoop);
	return mlir::success();
}

// indexes a list returned by a reflection builtin, such as field_types(T)[i]
mlir::LogicalResult ArrayAccess::evaluate(CompileTimeEvaluator& evaluator)
{
	if (evaluator.isInterpreting())
		return interpretOperation(getOperation(), evaluator);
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
	auto value = evaluator.getAssigned(getValue());
	if (mlir::failed(value))
		return mlir::failure();
	auto* object = (*value)->getComposite();
	if (object == nullptr)
		return mlir::emitError(getLoc())
					 << "this value is used before it is initialized";
	auto index = concreteMemberIndex(*this, object->type, getMemberIndex());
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
	if (checkReturnedType(evaluator, *this, *result).failed())
		return mlir::failure();
	CtValue value(mlir::TypeAttr::get(*result));
	value.origin = getShugarizedType().getLocation().getStart();
	evaluator.setReturned(std::move(value));
	return mlir::success();
}

mlir::LogicalResult ReturnStatement::evaluate(CompileTimeEvaluator& evaluator)
{
	if (evaluator.isInterpreting())
		return interpretOperation(getOperation(), evaluator);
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
	result->origin = getLoc();
	evaluator.setReturned(std::move(*result));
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
					evaluator.newSlot(CtValue(mlir::TypeAttr::get(*type))));
			continue;
		}
		auto value = evaluator.getValue(argument);
		if (mlir::failed(value))
			return mlir::failure();
		arguments.push_back(evaluator.newSlot(std::move(*value)));
	}

	auto result = evaluateCompileTimeCall(
			getOperation()->getParentOfType<mlir::ModuleOp>(),
			getCalleeName(),
			arguments,
			getLoc());
	if (mlir::failed(result))
		return mlir::failure();
	evaluator.setValue(getResult(), std::move(*result));
	return mlir::success();
}

mlir::LogicalResult Yield::evaluate(CompileTimeEvaluator& evaluator)
{
	evaluator.setYielded(getArguments());
	if (evaluator.isInterpreting())
		return evaluator.endLifetimes(getOperation());
	return mlir::success();
}

mlir::LogicalResult Comment::evaluate(CompileTimeEvaluator&)
{
	return mlir::success();
}

// at compile time these carry no value, the operations using them only look
// at the types of their results.
mlir::LogicalResult ValueUpcastOp::evaluate(CompileTimeEvaluator& evaluator)
{
	if (evaluator.isInterpreting())
		return interpretOperation(getOperation(), evaluator);
	return mlir::success();
}

mlir::LogicalResult TemplateInstantiationOp::evaluate(
		CompileTimeEvaluator& evaluator)
{
	if (evaluator.isInterpreting())
		return interpretOperation(getOperation(), evaluator);
	return mlir::success();
}

mlir::LogicalResult StaticPrintOp::evaluate(CompileTimeEvaluator& evaluator)
{
	// the compiler printed it already, programs do not print it when they run
	if (evaluator.isInterpreting())
		return mlir::success();
	std::string text;
	if (getPrintedType().has_value())
	{
		auto type = evaluator.instantiate(*getPrintedType(), getLoc());
		if (mlir::failed(type))
			return mlir::failure();
		// a long type is laid out as a tree, one argument per line, so the
		// result of type maps can be read
		text = breakLongType(prettyType(*type), 0, 0);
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
		// an expression that is a type, as the result of a type map
		auto* slot = evaluator.lookUpSlot(*value);
		if (slot != nullptr and slot->isAssigned() and
				mlir::isa_and_nonnull<mlir::TypeAttr>(slot->getAttribute()))
			text = breakLongType(text, 0, 0);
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
	{
		if (evaluator.isInterpreting())
			return interpretOperation(getOperation(), evaluator);
		return unsupported(getOperation());
	}
	CtValue value(getValue());
	// the attribute of integer constants is 64 bits wide, as in Byte constants
	if (auto integer = mlir::dyn_cast<IntegerType>(getResult().getType()))
		value = CtValue::integer(value.getInt(), integer.getSize());
	evaluator.setValue(getResult(), std::move(value));
	return mlir::success();
}

// the type of the value held by a local, or nullptr when it holds a type or
// is not assigned
static mlir::Type typeOfHeldValue(
		CompileTimeEvaluator& evaluator, mlir::Value value)
{
	auto* slot = evaluator.lookUpSlot(value);
	if (slot == nullptr or not slot->isAssigned())
		return nullptr;
	auto* context = value.getContext();
	if (mlir::isa_and_nonnull<mlir::StringAttr>(slot->getAttribute()))
		return StringLiteralType::get(context);
	switch (slot->getKind())
	{
		case CtValue::Kind::composite:
			return slot->getComposite()->type;
		case CtValue::Kind::integer:
			return IntegerType::get(context, slot->getWidth());
		case CtValue::Kind::real:
			return FloatType::get(context);
		case CtValue::Kind::boolean:
			return BoolType::get(context);
		default:
			return nullptr;
	}
}

mlir::LogicalResult IsOp::evaluate(CompileTimeEvaluator& evaluator)
{
	if (evaluator.isInterpreting())
		return interpretOperation(getOperation(), evaluator);
	auto subject = evaluator.getType(getExpression());
	// a local declared with a type parameter, as in let v : T, has a
	// placeholder type: its type is the one of the value it holds
	if (mlir::isa<TemplateParameterType>(getExpression().getType()))
		if (auto held = typeOfHeldValue(evaluator, getExpression()))
			subject = held;
	auto target = evaluator.instantiate(getTypeOrTrait(), getLoc());
	if (mlir::failed(subject) or mlir::failed(target))
		return mlir::failure();
	bool result = *subject == *target;
	if (auto trait = mlir::dyn_cast<TraitMetaType>(*target))
		result =
				trait.typeRespectsTrait(getLoc(), *subject, evaluator.getSymbolTable())
						.succeeded();
	evaluator.setValue(getResult(), CtValue::boolean(result));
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

// brackets are the value they enclose
mlir::LogicalResult BracketsOp::evaluate(CompileTimeEvaluator& evaluator)
{
	if (evaluator.isInterpreting())
	{
		auto slot = evaluator.getSlot(getInput());
		if (mlir::failed(slot))
			return mlir::failure();
		evaluator.bind(getResult(), *slot);
		return mlir::success();
	}
	auto operand = evaluator.getValue(getInput());
	if (mlir::failed(operand))
		return mlir::failure();
	evaluator.setValue(getResult(), std::move(*operand));
	return mlir::success();
}

mlir::LogicalResult NotOp::evaluate(CompileTimeEvaluator& evaluator)
{
	auto operand = evaluator.getBool(getOperand());
	if (mlir::failed(operand))
		return mlir::failure();
	evaluator.setValue(getResult(), CtValue::boolean(not *operand));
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
	evaluator.setValue(op->getResult(0), CtValue::boolean(result));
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

	mlir::FailureOr<CtValue> computeIntegers(
			mlir::Operation* op,
			bool interpreting,
			Arithmetic kind,
			int64_t lhs,
			int64_t rhs,
			unsigned width)
	{
		auto ulhs = static_cast<uint64_t>(lhs);
		auto urhs = static_cast<uint64_t>(rhs);
		auto result = [&](uint64_t value) {
			return CtValue::integer(static_cast<int64_t>(value), width);
		};
		if ((kind == Arithmetic::div or kind == Arithmetic::reminder) and rhs == 0)
		{
			mlir::emitError(op->getLoc())
					<< "division by zero"
					<< (interpreting ? "" : " during compile time evaluation");
			return mlir::failure();
		}

		switch (kind)
		{
			case Arithmetic::add:
				return result(ulhs + urhs);
			case Arithmetic::sub:
				return result(ulhs - urhs);
			case Arithmetic::mul:
				return result(ulhs * urhs);
			case Arithmetic::div:
				// the only quotient that overflows, it wraps around
				if (rhs == -1)
					return result(0 - ulhs);
				return result(static_cast<uint64_t>(lhs / rhs));
			case Arithmetic::reminder:
				if (rhs == -1)
					return result(0);
				return result(static_cast<uint64_t>(lhs % rhs));
			case Arithmetic::less:
				return CtValue::boolean(lhs < rhs);
			case Arithmetic::lessEqual:
				return CtValue::boolean(lhs <= rhs);
			case Arithmetic::greater:
				return CtValue::boolean(lhs > rhs);
			case Arithmetic::greaterEqual:
				return CtValue::boolean(lhs >= rhs);
			case Arithmetic::equal:
				return CtValue::boolean(lhs == rhs);
			case Arithmetic::notEqual:
				return CtValue::boolean(lhs != rhs);
		}
		llvm_unreachable("unhandled arithmetic operation");
	}

	CtValue computeFloats(Arithmetic kind, double lhs, double rhs)
	{
		switch (kind)
		{
			case Arithmetic::add:
				return CtValue::real(lhs + rhs);
			case Arithmetic::sub:
				return CtValue::real(lhs - rhs);
			case Arithmetic::mul:
				return CtValue::real(lhs * rhs);
			case Arithmetic::div:
				return CtValue::real(lhs / rhs);
			case Arithmetic::reminder:
				return CtValue::real(std::fmod(lhs, rhs));
			case Arithmetic::less:
				return CtValue::boolean(lhs < rhs);
			case Arithmetic::lessEqual:
				return CtValue::boolean(lhs <= rhs);
			case Arithmetic::greater:
				return CtValue::boolean(lhs > rhs);
			case Arithmetic::greaterEqual:
				return CtValue::boolean(lhs >= rhs);
			case Arithmetic::equal:
				return CtValue::boolean(lhs == rhs);
			case Arithmetic::notEqual:
				return CtValue::boolean(lhs != rhs);
		}
		llvm_unreachable("unhandled arithmetic operation");
	}

	mlir::LogicalResult evaluateArithmetic(
			mlir::Operation* op, CompileTimeEvaluator& evaluator, Arithmetic kind)
	{
		using Kind = CtValue::Kind;
		auto lhsSlot = evaluator.getInitialized(op->getOperand(0));
		if (mlir::failed(lhsSlot))
			return mlir::failure();
		auto rhsSlot = evaluator.getInitialized(op->getOperand(1));
		if (mlir::failed(rhsSlot))
			return mlir::failure();
		const CtValue& lhs = **lhsSlot;
		const CtValue& rhs = **rhsSlot;

		bool equality = kind == Arithmetic::equal or kind == Arithmetic::notEqual;
		mlir::FailureOr<CtValue> result = mlir::failure();
		if (lhs.getKind() == Kind::boolean and rhs.getKind() == Kind::boolean and
				equality)
			result = CtValue::boolean(
					(lhs.getBool() == rhs.getBool()) == (kind == Arithmetic::equal));
		else if (
				mlir::isa_and_nonnull<mlir::StringAttr>(lhs.getAttribute()) and
				mlir::isa_and_nonnull<mlir::StringAttr>(rhs.getAttribute()) and
				equality)
			result = CtValue::boolean(
					(lhs.getAttribute() == rhs.getAttribute()) ==
					(kind == Arithmetic::equal));
		else if (
				lhs.getKind() == Kind::pointer and rhs.getKind() == Kind::pointer and
				equality)
			result = CtValue::boolean(
					(lhs.getPointer() == rhs.getPointer()) ==
					(kind == Arithmetic::equal));
		else if (
				lhs.getKind() == Kind::integer and rhs.getKind() == Kind::integer and
				lhs.getWidth() == rhs.getWidth())
			result = computeIntegers(
					op,
					evaluator.isInterpreting(),
					kind,
					lhs.getInt(),
					rhs.getInt(),
					lhs.getWidth());
		else if (lhs.getKind() == Kind::real and rhs.getKind() == Kind::real)
			result = computeFloats(kind, lhs.getReal(), rhs.getReal());
		else
			return unsupported(op);

		if (mlir::failed(result))
			return mlir::failure();
		evaluator.setValue(op->getResult(0), std::move(*result));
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
	auto operand = evaluator.getInitialized(getLhs());
	if (mlir::failed(operand))
		return mlir::failure();
	const CtValue& value = **operand;
	CtValue result;
	if (value.getKind() == CtValue::Kind::integer)
		result = CtValue::integer(
				static_cast<int64_t>(0 - static_cast<uint64_t>(value.getInt())),
				value.getWidth());
	else if (value.getKind() == CtValue::Kind::real)
		result = CtValue::real(-value.getReal());
	else
		return unsupported(getOperation());
	evaluator.setValue(getResult(), std::move(result));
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
	evaluator.setValue(op->getResult(0), CtValue::boolean(*result));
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

llvm::SmallVector<CompileTimeFunctionOp, 4>
mlir::rlc::compileTimeFunctionsNamed(
		mlir::ModuleOp module, llvm::StringRef name)
{
	if (const auto* names = FunctionNamesScope::of(module))
		return llvm::to_vector<4>(names->compileTimeFunctions(name));
	llvm::SmallVector<CompileTimeFunctionOp, 4> found;
	for (auto fun : module.getOps<CompileTimeFunctionOp>())
		if (fun.getUnmangledName() == name)
			found.push_back(fun);
	return found;
}

CompileTimeFunctionOp mlir::rlc::lookUpCompileTimeFunction(
		mlir::ModuleOp module, llvm::StringRef name)
{
	// Overloads share their signature, which is not resolved yet in those that
	// wait for the types generated by actions.
	CompileTimeFunctionOp deferred = nullptr;
	for (auto fun : compileTimeFunctionsNamed(module, name))
	{
		if (not fun->hasAttr(deferredTypeNamesAttr))
			return fun;
		if (not deferred)
			deferred = fun;
	}
	return deferred;
}

bool mlir::rlc::isCompileTimeList(mlir::Type type)
{
	auto array = mlir::dyn_cast<ArrayType>(type);
	if (not array)
		return false;
	auto size = mlir::dyn_cast<TemplateParameterType>(array.getSize());
	return size and size.isIntParameter() and size.getName() == "size";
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
				TemplateParameterType::get(context, "size", nullptr, mlir::rlc::IntegerType::getInt64(context)));
	};
	mlir::Type result;
	if (name == "field_paths" or name == "path_steps" or name == "field_types" or
			name == "alternative_types" or name == "function_inputs")
		result = list(type);
	else if (name == "field_names")
		result = list(StringLiteralType::get(context));
	else if (
			name == "field_count" or name == "array_size" or
			name == "alternative_count")
		result = IntegerType::getInt64(context);
	else if (name == "type_name" or name == "source_location" or name == "function_name")
		result = StringLiteralType::get(context);
	else if (
			name == "is_class" or name == "is_alternative" or name == "is_array" or
			name == "is_enumeration" or name == "function_is_member")
		result = BoolType::get(context);
	else if (
			name == "indexed_path" or name == "path_root" or
			name == "element_type" or name == "function_result")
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
	if (const auto* names = FunctionNamesScope::of(module))
		return not names->hasFunction(name);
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
	// The root of a path, and its steps as types: PathField<"name"> for a
	// field, and an index step as it is, PathIndex<Int, N> or Int.
	if (name == "path_root" || name == "path_steps")
	{
		auto path = asPath(type);
		if (!path)
		{
			mlir::emitError(callLocation) << name << " requires a Path";
			return nullptr;
		}
		auto steps = path.getExplicitTemplateParameters();
		if (name == "path_root")
			return mlir::TypeAttr::get(steps.front());
		llvm::SmallVector<mlir::Attribute> result;
		for (auto step : steps.drop_front())
		{
			if (auto literal = mlir::dyn_cast<ValueLiteralType>(step);
					literal and mlir::isa<mlir::StringAttr>(literal.getValue()))
			{
				auto field = ClassType::getIdentified(context, "PathField", { step });
				if (!field.isInitialized())
					(void) field.setBody(
							{ ClassFieldAttr::get("unused", BoolType::get(context)) });
				step = field;
			}
			result.push_back(mlir::TypeAttr::get(step));
		}
		return mlir::ArrayAttr::get(context, result);
	}
	if (name == "field_paths" || name == "indexed_path")
	{
		auto path = asPath(type);
		if (!path)
		{
			mlir::emitError(callLocation) << name << " requires a Path";
			return nullptr;
		}
		llvm::SmallVector<mlir::Type> owners;
		CtSessionScope session;
		llvm::SmallVector<mlir::Type> steps(path.getExplicitTemplateParameters());
		if (name == "indexed_path")
		{
			auto depth = llvm::count_if(llvm::drop_begin(steps), [](mlir::Type step) {
				return !mlir::isa<ValueLiteralType>(step);
			});
			auto index = ClassType::getIdentified(
					context,
					"PathIndex",
					{ IntegerType::getInt64(context),
						IntegerLiteralType::get(context, depth) });
			if (!index.isInitialized())
				(void) index.setBody(
						{ ClassFieldAttr::get("unused", BoolType::get(context)) });
			steps.push_back(index);
			path = makePath(steps);
		}
		if (failed(walkPath(path, callLocation, owners, session.get().getBuilder(module).getSymbolTable())))
			return nullptr;
		if (name == "indexed_path")
			return mlir::TypeAttr::get(path);
		llvm::SmallVector<mlir::Attribute> paths;
		if (auto cls = mlir::dyn_cast<ClassType>(owners.back()))
			for (auto member : cls.getMembers())
			{
				steps.push_back(
						ValueLiteralType::get(
								context,
								StringLiteralType::get(context),
								mlir::StringAttr::get(context, member.getName())));
				paths.push_back(mlir::TypeAttr::get(makePath(steps)));
				steps.pop_back();
			}
		return mlir::ArrayAttr::get(context, paths);
	}
	if (name == "function_name" or name == "function_is_member" or
			name == "function_inputs" or name == "function_result")
	{
		auto literal = mlir::dyn_cast<ValueLiteralType>(type);
		if (literal and mlir::isa<mlir::FunctionType>(literal.getValueType()))
		{
			auto reference = mlir::cast<NameLiteralAttr>(literal.getValue());
			if (name == "function_is_member")
				return mlir::BoolAttr::get(context, not reference.getQualifier().getValue().empty());
			if (name == "function_name")
				return reference.getName();
			for (auto fun : module.getOps<FunctionOp>())
			{
				if (not matchesFunctionReference(fun, reference))
					continue;
				auto signature = fun.getFunctionType();
				if (name == "function_result")
					return mlir::TypeAttr::get(signature.getNumResults() ?
							signature.getResult(0) : VoidType::get(context));
				llvm::SmallVector<mlir::Attribute> inputs;
				for (auto input : signature.getInputs())
					inputs.push_back(mlir::TypeAttr::get(input));
				return mlir::ArrayAttr::get(context, inputs);
			}
		}
		mlir::emitError(callLocation) << name << " requires a function reference";
		return nullptr;
	}
	if (name == "type_name")
		return mlir::StringAttr::get(context, prettyType(type));
	if (name == "is_class")
		return mlir::BoolAttr::get(context, mlir::isa<ClassType>(type));
	// the classes declared with enum, which have the is_enum function the
	// compiler declares for them; a builtin named is_enum would be hidden by
	// those functions
	if (name == "is_enumeration")
	{
		bool isEnum = false;
		for (auto fun : module.getOps<FunctionOp>())
			if (fun.getUnmangledName() == "is_enum" and fun->hasAttr("enum_method") and
					fun.getFunctionType().getNumInputs() == 1 and
					fun.getFunctionType().getInput(0) == type)
				isEnum = true;
		return mlir::BoolAttr::get(context, isEnum);
	}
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

namespace
{
	struct TypeMatch
	{
		explicit TypeMatch(CompileTimeFunctionOp candidate)
				: function(candidate),
					patterns(candidate->getAttrOfType<mlir::ArrayAttr>("type_patterns"))
		{
		}
		CompileTimeFunctionOp function;
		mlir::ArrayAttr patterns;
		llvm::DenseMap<TemplateParameterType, mlir::Type> deductions;
	};

	// A pattern A is more specific than B when B accepts A but A does not
	// accept B. Incomparable matches must not depend on import order.
	bool acceptsPatterns(
			OverloadResolver& resolver,
			mlir::Location location,
			mlir::ArrayAttr general,
			mlir::ArrayAttr specific)
	{
		if (!general)
			return true;
		if (!specific)
			return false;
		llvm::DenseMap<TemplateParameterType, mlir::Type> bindings;
		for (auto [lhs, rhs] : llvm::zip(
						 general.getAsValueRange<mlir::TypeAttr>(),
						 specific.getAsValueRange<mlir::TypeAttr>()))
		{
			if (mlir::isa<TypeType>(lhs))
				continue;
			if (mlir::isa<TypeType>(rhs) ||
					resolver.deduceSubstitutions(location, bindings, lhs, rhs).failed())
				return false;
		}
		return true;
	}

	// An explicit Int step matches the index type. A template parameter
	// captures the full PathIndex so separate dimensions remain distinct.
	mlir::Type matchPathIndices(ClassType pattern, ClassType actual)
	{
		auto expected = pattern.getExplicitTemplateParameters();
		auto steps = actual.getExplicitTemplateParameters();
		if (expected.size() != steps.size())
			return actual;
		llvm::SmallVector<mlir::Type> projected;
		for (size_t i = 1; i < steps.size(); ++i)
		{
			if (!mlir::isa<IntegerType>(expected[i]))
				continue;
			auto index = mlir::dyn_cast<ClassType>(steps[i]);
			if (!index || index.getName() != "PathIndex" ||
					index.getExplicitTemplateParameters().size() != 2)
				continue;
			if (projected.empty())
				projected.append(steps.begin(), steps.end());
			projected[i] = index.getExplicitTemplateParameters().front();
		}
		return projected.empty() ? actual : makePath(projected);
	}

	mlir::FailureOr<TypeMatch> resolveTypeOverload(
			mlir::ModuleOp module,
			llvm::StringRef name,
			llvm::MutableArrayRef<CtValue> values,
			mlir::Location location,
			CtSession& session)
	{
		llvm::SmallVector<TypeMatch> matches;
		// Only maps perform contextual dispatch. Ordinary functions can
		// take a Path as data without implicitly projecting its leaf.
		ClassType path;
		auto declaration = lookUpCompileTimeFunction(module, name);
		if (values.size() == 1 &&
				(declaration->hasAttr("map_row") || declaration->hasAttr("map_extra")))
			if (auto attr = mlir::dyn_cast_if_present<mlir::TypeAttr>(
							values.front().getAttribute()))
				path = asPath(attr.getValue());
		llvm::SmallVector<mlir::Type> owners;
		if (path && failed(walkPath(
										path,
										location,
										owners,
										session.getBuilder(module).getSymbolTable())))
			return mlir::failure();
		for (size_t offset = 0;; ++offset)
		{
			bool contextual = offset + 1 < owners.size();
			if (path)
			{
				mlir::Type input = owners[offset];
				if (contextual)
				{
					llvm::SmallVector<mlir::Type> suffix{ input };
					auto rest =
							path.getExplicitTemplateParameters().drop_front(offset + 1);
					suffix.append(rest.begin(), rest.end());
					input = makePath(suffix);
				}
				values.front() = CtValue(mlir::TypeAttr::get(input));
			}
			for (auto candidate : compileTimeFunctionsNamed(module, name))
			{
				// A rule whose pattern names a type generated by an action cannot
				// match before that type exists.
				if (candidate->hasAttr(deferredTypeNamesAttr))
					continue;
				TypeMatch match(candidate);
				if (contextual &&
						(!match.patterns ||
						 !asPath(mlir::cast<mlir::TypeAttr>(match.patterns[0]).getValue())))
					continue;
				if (match.patterns)
				{
					OverloadResolver resolver(
							session.getBuilder(module).getSymbolTable());
					bool valid = true;
					for (auto [pattern, value] : llvm::zip(
									 match.patterns.getAsValueRange<mlir::TypeAttr>(), values))
					{
						if (mlir::isa<TypeType>(pattern))
							continue;
						auto actual =
								mlir::cast<mlir::TypeAttr>(value.getAttribute()).getValue();
						if (contextual)
							actual = matchPathIndices(asPath(pattern), asPath(actual));
						if (resolver
										.deduceSubstitutions(
												location, match.deductions, pattern, actual)
										.failed())
						{
							valid = false;
							break;
						}
					}
					if (!valid)
						continue;
				}
				matches.push_back(std::move(match));
			}
			if (!contextual || !matches.empty())
				break;
		}
		if (matches.empty())
			return mlir::emitError(location)
						 << "no matching type overload for " << prettyCall(name, values);
		if (matches.size() == 1)
			return std::move(matches.front());
		OverloadResolver resolver(session.getBuilder(module).getSymbolTable());
		for (auto& match : matches)
		{
			if (llvm::all_of(matches, [&](const TypeMatch& other) {
						return &other == &match ||
									 (acceptsPatterns(
												resolver, location, other.patterns, match.patterns) &&
										!acceptsPatterns(
												resolver, location, match.patterns, other.patterns));
					}))
				return std::move(match);
		}
		auto diagnostic = mlir::emitError(location)
											<< "ambiguous type overload for "
											<< prettyCall(name, values);
		for (auto& match : matches)
			diagnostic.attachNote(match.function.getLoc()) << "matching definition";
		return mlir::failure();
	}
}	 // namespace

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
		if (name == "source_location")
		{
			auto loc = values.size() == 1
										 ? mlir::dyn_cast_if_present<mlir::FileLineColLoc>(values.front().origin)
										 : mlir::FileLineColLoc();
			if (not loc)
				return mlir::emitError(callLocation, "source_location requires a type returned by a compile time call");
			return CtValue(mlir::StringAttr::get(module.getContext(),
					(loc.getFilename().getValue() + ":" + llvm::Twine(loc.getLine()) +
					 ":" + llvm::Twine(loc.getColumn())).str()));
		}
		llvm::SmallVector<mlir::Attribute, 2> attributes;
		for (auto& value : values)
			attributes.push_back(value.toAttribute(module.getContext()));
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

	// Reuse the symbol table of the outer evaluation for nested type calls.
	CtSessionScope scope;
	auto match =
			resolveTypeOverload(module, name, values, callLocation, scope.get());
	if (mlir::failed(match))
		return mlir::failure();
	llvm::SmallVector<CtValue*> projected(arguments);
	if (values.size() == 1 &&
			mlir::isa_and_nonnull<mlir::TypeAttr>(values.front().getAttribute()))
		projected.front() = &values.front();
	CompileTimeEvaluator frame(
			module, match->function.getOperation(), projected, callLocation);
	frame.getSubstitutions() = TypeSubstitution(match->deductions);
	evaluationDepth++;
	auto result = frame.run();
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
	std::deque<CtValue> storage;
	llvm::SmallVector<CtValue*, 2> slots;
	for (auto argument : arguments)
	{
		storage.emplace_back(argument);
		slots.push_back(&storage.back());
	}
	auto result = evaluateCompileTimeCall(module, name, slots, callLocation);
	if (mlir::failed(result))
		return nullptr;
	if (auto* object = result->getComposite())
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
	return result->toAttribute(module.getContext());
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
		if (auto attribute = slot->toAttribute(value.getContext()))
			return attribute;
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
	if (mlir::isa<TypeType>(call.getResult().getType()))
	{
		assert(call.getResult().use_empty());
		call.erase();
		return;
	}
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

bool mlir::rlc::dependsOnFieldLoop(mlir::Operation* op)
{
	if (op == nullptr or op->getParentOfType<ForFieldStatement>() == nullptr)
		return false;
	bool depends = false;
	mlir::AttrTypeWalker walker;
	walker.addWalk([&](TemplateParameterType) { depends = true; });
	walker.walk(op->getAttrDictionary());
	if (auto expression = mlir::dyn_cast<TypeExpressionOp>(op))
		walker.walk(expression.getType());
	for (auto operand : op->getOperands())
		depends = depends or dependsOnFieldLoop(operand.getDefiningOp());
	return depends;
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
	root->walk([&](CompileTimeCallOp call) {
		if (not dependsOnFieldLoop(call))
			calls.push_back(call);
	});
	for (auto call : calls)
	{
		if (call.getValueAttr() or mlir::isa<TypeType>(call.getResult().getType()))
			continue;
		CompileTimeEvaluator evaluator(module, call.getLoc());
		auto value = evaluator.evaluateExpression(call.getResult());
		if (mlir::failed(value))
			return mlir::failure();
		call.setValueAttr(*value);
	}
	// Fold consumers before discarding their compile-time type operands.
	for (auto call : llvm::reverse(calls))
		replaceWithConstant(call);

	llvm::SmallVector<TypeExpressionOp, 2> typeExpressions;
	root->walk([&](TypeExpressionOp expression) {
		if (expression.getResult().use_empty())
			typeExpressions.push_back(expression);
	});
	for (auto expression : typeExpressions)
		expression.erase();
	return mlir::success();
}
