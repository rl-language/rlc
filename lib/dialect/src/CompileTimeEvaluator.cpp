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

	CompileTimeFunctionOp lookUp(mlir::ModuleOp module, llvm::StringRef name)
	{
		for (auto fun : module.getOps<CompileTimeFunctionOp>())
			if (fun.getUnmangledName() == name)
				return fun;
		return nullptr;
	}

	std::string prettyCall(llvm::StringRef name, llvm::ArrayRef<mlir::Type> args)
	{
		std::string text = name.str() + "(";
		for (auto [index, argument] : llvm::enumerate(args))
		{
			if (index != 0)
				text += ", ";
			text += prettyType(argument);
		}
		return text + ")";
	}
}	 // namespace

// evaluator

CompileTimeEvaluator::CompileTimeEvaluator(
		mlir::ModuleOp module,
		CompileTimeFunctionOp fun,
		llvm::ArrayRef<mlir::Type> arguments,
		mlir::Location callLocation)
		: module(module), fun(fun), callLocation(callLocation)
{
	for (auto [parameter, argument] :
			 llvm::zip(fun.getBody().front().getArguments(), arguments))
		substitutions[parameter.getType()] = argument;
}

CompileTimeEvaluator::CompileTimeEvaluator(
		mlir::ModuleOp module, mlir::Location location)
		: module(module), fun(nullptr), callLocation(location)
{
}

mlir::Type CompileTimeEvaluator::run()
{
	assert(fun != nullptr);
	if (mlir::failed(runRegion(fun.getBody())))
		return nullptr;
	if (not returned.has_value())
	{
		mlir::emitError(
				callLocation,
				"compile time function " + fun.getUnmangledName() +
						" reached its end without returning a type");
		return nullptr;
	}
	return *returned;
}

mlir::LogicalResult CompileTimeEvaluator::runRegion(mlir::Region& region)
{
	if (region.empty())
		return mlir::success();
	for (auto& op : region.front())
	{
		if (returned.has_value())
			return mlir::success();
		auto evaluable = mlir::dyn_cast<CompileTimeEvaluable>(op);
		if (not evaluable)
			return unsupported(&op);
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
	if (auto found = values.find(value); found != values.end())
	{
		if (auto attr = mlir::dyn_cast<mlir::BoolAttr>(found->second))
			return std::string(attr.getValue() ? "true" : "false");
		if (auto attr = mlir::dyn_cast<mlir::IntegerAttr>(found->second))
			return std::to_string(attr.getInt());
		if (auto attr = mlir::dyn_cast<mlir::FloatAttr>(found->second))
		{
			llvm::SmallString<16> text;
			attr.getValue().toString(text);
			return text.str().str();
		}
	}

	auto argument = mlir::dyn_cast<mlir::BlockArgument>(value);
	if (fun != nullptr and argument != nullptr and
			argument.getOwner() == &fun.getBody().front())
	{
		auto type = instantiate(argument.getType(), location);
		if (mlir::failed(type))
			return mlir::failure();
		return prettyType(*type);
	}

	return mlir::emitError(location)
				 << "static_print can only print types and values known at compile "
						"time";
}

void CompileTimeEvaluator::setValue(mlir::Value value, mlir::Attribute result)
{
	values[value] = result;
}

mlir::FailureOr<bool> CompileTimeEvaluator::getBool(mlir::Value value)
{
	auto found = values.find(value);
	if (found != values.end())
		if (auto attr = mlir::dyn_cast<mlir::BoolAttr>(found->second))
			return attr.getValue();
	auto* op = value.getDefiningOp();
	return unsupported(op != nullptr ? op : fun.getOperation());
}

void CompileTimeEvaluator::setYielded(mlir::ValueRange values)
{
	yielded.assign(values.begin(), values.end());
}

mlir::FailureOr<mlir::Type> CompileTimeEvaluator::instantiate(
		mlir::Type type, mlir::Location location)
{
	auto replaced = type.replace([this](mlir::Type sub) -> ReplaceResult {
		if (auto found = substitutions.find(sub); found != substitutions.end())
			return std::pair{ found->second, mlir::WalkResult::skip() };
		return std::nullopt;
	});
	return evaluateCalls(replaced, location);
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

		auto evaluated =
				evaluateCompileTimeCall(module, call.getName(), arguments, location);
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

mlir::LogicalResult ReturnTypeStatement::evaluate(
		CompileTimeEvaluator& evaluator)
{
	auto result = evaluator.instantiate(getReturned(), getLoc());
	if (mlir::failed(result))
		return mlir::failure();
	evaluator.setReturned(*result);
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
	auto subject = evaluator.instantiate(getExpression().getType(), getLoc());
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
	auto subject = evaluator.instantiate(getInput().getType(), getLoc());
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

mlir::Type mlir::rlc::evaluateCompileTimeCall(
		mlir::ModuleOp module,
		llvm::StringRef name,
		llvm::ArrayRef<mlir::Type> arguments,
		mlir::Location callLocation)
{
	auto fun = lookUp(module, name);
	if (fun == nullptr)
	{
		mlir::emitError(
				callLocation, "No known compile time function named " + name);
		return nullptr;
	}

	if (not fun.getTypeChecked())
	{
		mlir::emitError(
				callLocation,
				"compile time function " + name +
						" cannot be called here yet: calls are supported in the signatures "
						"and bodies of functions, not in class fields or global type "
						"aliases");
		return nullptr;
	}

	auto parameterKinds = fun.getFunctionType().getInputs();
	if (parameterKinds.size() != arguments.size())
	{
		mlir::emitError(callLocation)
				<< "compile time function " << name << " expects "
				<< parameterKinds.size() << " arguments, but " << arguments.size()
				<< " were provided";
		return nullptr;
	}

	if (evaluationDepth >= maxEvaluationDepth)
	{
		mlir::emitError(callLocation)
				<< "evaluation of " << prettyCall(name, arguments)
				<< " exceeded the maximum depth of " << maxEvaluationDepth
				<< " nested compile time calls";
		return nullptr;
	}

	evaluationDepth++;
	auto result =
			CompileTimeEvaluator(module, fun, arguments, callLocation).run();
	evaluationDepth--;

	// errors of nested calls point inside the compile time functions, the
	// outermost call says which evaluation they belong to.
	if (result == nullptr and evaluationDepth == 0)
		mlir::emitRemark(callLocation)
				<< "while evaluating " << prettyCall(name, arguments);
	return result;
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
