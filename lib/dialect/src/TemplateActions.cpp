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
#include "rlc/dialect/TemplateActions.hpp"

#include "rlc/dialect/ActionLiveness.hpp"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Dialect.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/SymbolTable.h"
#include "rlc/dialect/TypeSubstitution.hpp"

static mlir::rlc::RLCDialect::ActionTemplates& templatesOf(
		mlir::MLIRContext* context)
{
	return context->getLoadedDialect<mlir::rlc::RLCDialect>()->actionTemplates;
}

static mlir::rlc::RLCDialect::ActionTemplates& templatesOf(
		mlir::rlc::ClassType type)
{
	return static_cast<mlir::rlc::RLCDialect&>(type.getDialect()).actionTemplates;
}

mlir::Type mlir::rlc::actionTemplateCopy(ClassType type)
{
	auto& templates = templatesOf(type);
	if (not templates.functions.contains(type.getName()))
		return nullptr;
	if (auto copy = templates.copies.lookup(type))
		return copy;
	// a type kept for printing holds the names of the aliases
	llvm::SmallVector<mlir::Type, 2> arguments;
	for (auto argument : type.getExplicitTemplateParameters())
		arguments.push_back(removeCompileTimeShugar(argument));
	return templates.copies.lookup(
			ClassType::getIdentified(type.getContext(), type.getName(), arguments));
}

mlir::rlc::ClassType mlir::rlc::actionTemplateOriginal(ClassType cls)
{
	auto original = templatesOf(cls).originals.lookup(cls);
	return original ? mlir::cast<ClassType>(original) : cls;
}

bool mlir::rlc::isActionTemplateFrame(mlir::Type type)
{
	auto cls = mlir::dyn_cast_or_null<ClassType>(type);
	return cls and templatesOf(cls).functions.contains(cls.getName());
}

bool mlir::rlc::lacksActionTemplateCopy(mlir::Type type)
{
	return isActionTemplateFrame(type) and isTemplateType(type).failed() and
				 not actionTemplateCopy(mlir::cast<ClassType>(type));
}

void mlir::rlc::emitMissingActionTemplateCopy(
		mlir::Location location, ClassType type)
{
	auto arguments = prettyType(type);
	arguments.erase(0, type.getName().size());
	auto function =
			templatesOf(type).functions.lookup(type.getName()) + arguments;
	mlir::emitError(location)
			<< function << " does not exist, declare it with a line as act NAME -> "
			<< "TYPE = " << function;
}

void mlir::rlc::emitMissingActionTemplateCopy(
		mlir::Location location, mlir::FunctionType signature)
{
	// round<T> returns it, its moves and its is_done start with it
	auto frame = signature.getNumResults() == 1 and
											 isActionTemplateFrame(signature.getResult(0))
									 ? signature.getResult(0)
									 : signature.getInput(0);
	emitMissingActionTemplateCopy(location, mlir::cast<ClassType>(frame));
}

mlir::rlc::ActionTemplate mlir::rlc::getActionTemplate(ActionFunction fun)
{
	return mlir::dyn_cast<ActionTemplate>(fun->getParentOp());
}

mlir::rlc::ActionInstance mlir::rlc::getActionInstance(ActionFunction fun)
{
	// the copies are the only action functions that are not in the source
	if (not isSynthetic(fun))
		return nullptr;
	auto module = fun->getParentOfType<mlir::ModuleOp>();
	for (auto instance : module.getOps<ActionInstance>())
		if (instance.getFrameName() == fun.getClassType().getName())
			return instance;
	return nullptr;
}

mlir::rlc::ActionFunction mlir::rlc::getActionTemplateCopy(
		ActionInstance instance)
{
	auto module = instance->getParentOfType<mlir::ModuleOp>();
	for (auto fun : module.getOps<ActionFunction>())
		if (isSynthetic(fun) and
				fun.getClassType().getName() == instance.getFrameName())
			return fun;
	return nullptr;
}

mlir::rlc::ActionTemplate mlir::rlc::findActionTemplate(
		mlir::ModuleOp module, llvm::StringRef name)
{
	for (auto action : module.getOps<ActionTemplate>())
		if (action.getFunction().getUnmangledName() == name)
			return action;
	return nullptr;
}

// Reports a line that refers to something that is not a template.
static mlir::LogicalResult emitUnknownTemplate(
		mlir::ModuleOp module, mlir::rlc::ActionInstance instance)
{
	using namespace mlir::rlc;
	auto name = instance.getTemplateName();
	auto location = instance.getTemplateLocation()
											? instance.getTemplateLocation()->getStart()
											: instance.getLoc();
	for (auto& op : module.getOps())
	{
		auto action = mlir::dyn_cast<ActionFunction>(op);
		auto fun = mlir::dyn_cast<FunctionOp>(op);
		if (action and not isSynthetic(action) and
				action.getUnmangledName() == name)
		{
			mlir::emitError(location) << name << " has no template parameters";
			return mlir::emitRemark(action.getLoc()) << "Declared here";
		}
		if (fun and fun.getUnmangledName() == name)
		{
			mlir::emitError(location) << name << " is not an action function";
			return mlir::emitRemark(fun.getLoc()) << "Declared here";
		}
	}
	return mlir::emitError(location)
				 << "No known template action function named " << name;
}

mlir::LogicalResult mlir::rlc::declareActionTemplates(mlir::ModuleOp module)
{
	auto& templates = templatesOf(module.getContext());
	templates = mlir::rlc::RLCDialect::ActionTemplates();

	mlir::OpBuilder builder(module.getContext());
	llvm::StringMap<ActionTemplate> byName;
	for (auto action : llvm::to_vector(module.getOps<ActionTemplate>()))
	{
		auto fun = action.getFunction();
		auto frame = fun.getClassType().getName();
		auto [previous, inserted] =
				byName.try_emplace(fun.getUnmangledName(), action);
		if (not inserted)
		{
			auto _ = logError(
					action,
					"Redefinition of template action function named " +
							fun.getUnmangledName());
			return logRemark(previous->second, "Previous definition here");
		}
		if (llvm::is_contained({ "Int", "Float", "Byte", "Bool" }, frame))
			return logError(
					action, "Action type cannot be primitive type " + frame.str());

		builder.setInsertionPoint(action);
		llvm::SmallVector<mlir::Type, 2> parameters(
				action.getTemplateParameters().getAsValueRange<mlir::TypeAttr>());
		auto declaration =
				ClassDeclaration::create(builder, action.getLoc(), frame, parameters);
		builder.createBlock(&declaration.getBody());
		markSynthetic(declaration);
		declaration->setAttr(actionTemplateFrameAttr, builder.getUnitAttr());
		templates.functions[frame] = fun.getUnmangledName().str();
	}

	for (auto instance : llvm::to_vector(module.getOps<ActionInstance>()))
	{
		auto original = byName.find(instance.getTemplateName());
		if (original == byName.end())
			return emitUnknownTemplate(module, instance);
		auto action = original->second;
		auto parameters = action.getTemplateParameters().size();
		if (instance.getTemplateArguments().size() != parameters)
			return logError(
					instance,
					instance.getTemplateName().str() + " has " +
							std::to_string(parameters) + " template parameter" +
							(parameters == 1 ? "" : "s") + ", but " +
							std::to_string(instance.getTemplateArguments().size()) +
							" arguments were written");

		builder.setInsertionPointAfter(instance);
		auto copy = mlir::cast<ActionFunction>(
				builder.clone(*action.getFunction().getOperation()));
		copy->setLoc(instance.getLoc());
		copy.setUnmangledName(instance.getName());
		copy.getResult().setType(mlir::FunctionType::get(
				module.getContext(),
				copy.getFunctionType().getInputs(),
				{ ClassType::getIdentified(
						module.getContext(), instance.getFrameName(), {}) }));
		if (auto classes = instance->getAttr("emit_classes"))
			copy->setAttr("emit_classes", classes);
		markSynthetic(copy);
	}
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::deduceActionInstance(
		mlir::ModuleOp module, ActionInstance instance)
{
	RLCTypeConverter converter(module);
	auto action = findActionTemplate(module, instance.getTemplateName());
	auto original = mlir::cast<ClassType>(converter.getTypes().getOne(
			action.getFunction().getClassType().getName()));
	auto parameters = original.getExplicitTemplateParameters();
	auto written = instance.getShugarizedTypes();
	auto arguments = converter.bindFunctionArguments(
			instance.getTemplateName(), parameters, written);
	if (mlir::failed(arguments))
		return mlir::failure();

	auto shown = converter.convertFunctionArguments(parameters, written);
	assert(mlir::succeeded(shown));
	llvm::SmallVector<mlir::Attribute> checked;
	for (auto [argument, type] : llvm::zip(written, *shown))
		checked.push_back(argument.replaceType(type));
	instance.setTemplateArgumentsAttr(
			mlir::ArrayAttr::get(module.getContext(), checked));

	auto& templates = templatesOf(original);
	auto type = ClassType::getIdentified(
			module.getContext(), original.getName(), *arguments);
	auto copy = ClassType::getIdentified(
			module.getContext(), instance.getFrameName(), {});
	auto [previous, inserted] = templates.copies.try_emplace(type, copy);
	if (not inserted)
	{
		auto name = mlir::cast<ClassType>(previous->second).getName();
		auto _ = logError(
				instance, prettyType(type) + " is already declared as " + name.str());
		for (auto other : module.getOps<ActionInstance>())
			if (other.getFrameName() == name)
				return logRemark(other, "Declared here");
		return mlir::failure();
	}
	templates.originals[copy] = type;
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::deduceActionTemplateParameters(
		ActionTemplate action, ModuleBuilder& builder)
{
	builder.getConverter().setErrorLocation(action.getLoc());
	llvm::SmallVector<mlir::Type, 2> parameters;
	for (auto type :
			 action.getTemplateParameters().getAsValueRange<mlir::TypeAttr>())
	{
		auto converted = builder.getConverter().convertType(type);
		if (not converted)
			return mlir::failure();
		parameters.push_back(converted);
	}
	rememberWrittenTraits(
			action, action.getTemplateParameters(), builder.getConverter());
	action.setTemplateParametersAttr(
			builder.getRewriter().getTypeArrayAttr(parameters));

	// the frame has no members until the body is type checked
	auto fun = action.getFunction();
	auto frame = ClassType::getIdentified(
			action.getContext(), fun.getClassType().getName(), parameters);
	fun.getResult().setType(mlir::FunctionType::get(
			action.getContext(), fun.getFunctionType().getInputs(), { frame }));
	return mlir::success();
}

void mlir::rlc::bindActionTemplateParameters(
		ActionFunction fun, ModuleBuilder& builder)
{
	if (auto action = getActionTemplate(fun))
	{
		for (auto type :
				 action.getTemplateParameters().getAsValueRange<mlir::TypeAttr>())
		{
			auto parameter = mlir::cast<TemplateParameterType>(type);
			builder.getConverter().registerType(parameter.getName(), parameter);
			if (parameter.getTrait())
				builder.addTraitToAviableOverloads(parameter.getTrait());
		}
		return;
	}
	auto instance = getActionInstance(fun);
	if (not instance)
		return;
	auto action = findActionTemplate(
			fun->getParentOfType<mlir::ModuleOp>(), instance.getTemplateName());
	for (auto [parameter, argument] : llvm::zip(
					 action.getTemplateParameters().getAsValueRange<mlir::TypeAttr>(),
					 instance.getShugarizedTypes()))
	{
		auto unchecked = mlir::dyn_cast<UncheckedTemplateParameterType>(parameter);
		builder.getConverter().registerType(
				unchecked ? unchecked.getName()
									: mlir::cast<TemplateParameterType>(parameter).getName(),
				removeCompileTimeShugar(argument.getType()));
	}
}

// fun<T> name(inputs) -> result, without a body
static void declarePart(
		mlir::rlc::ActionTemplate action,
		mlir::Location location,
		llvm::StringRef name,
		mlir::FunctionType type,
		llvm::ArrayRef<llvm::StringRef> argumentNames)
{
	using namespace mlir::rlc;
	mlir::OpBuilder builder(action);
	llvm::SmallVector<mlir::Type, 4> inputs;
	for (auto input : type.getInputs())
		inputs.push_back(decayCtxFrmType(input));
	llvm::SmallVector<mlir::Type, 2> parameters(
			action.getTemplateParameters().getAsValueRange<mlir::TypeAttr>());
	auto part = FunctionOp::create(
			builder,
			location,
			name,
			mlir::FunctionType::get(builder.getContext(), inputs, type.getResults()),
			FunctionInfoAttr::get(builder.getContext(), argumentNames),
			false,
			parameters);
	markSynthetic(part);
	part->setAttr(actionTemplatePartAttr, builder.getUnitAttr());
}

void mlir::rlc::declareActionTemplateFunction(ActionTemplate action)
{
	auto fun = action.getFunction();
	declarePart(
			action,
			action.getLoc(),
			fun.getUnmangledName(),
			fun.getFunctionType(),
			fun.getInfo().getArgNames());
	declarePart(
			action,
			action.getLoc(),
			"is_done",
			fun.getIsDoneFunctionType(),
			{ "frame" });
}

static void declareMoves(mlir::rlc::ActionTemplate action)
{
	using namespace mlir::rlc;
	auto fun = action.getFunction();
	llvm::SmallDenseSet<int, 4> declared;
	for (auto [index, statement] : numberedActionStatements(fun))
	{
		if (not declared.insert(index).second)
			continue;
		llvm::SmallVector<llvm::StringRef, 4> names({ "frame" });
		llvm::append_range(names, statement.getInfo().getArgNames());
		declarePart(
				action,
				statement.getLoc(),
				statement.getName(),
				fun.getSubActionType(index),
				names);
	}
}

// Gives the members they have to the types as Round<U> that were written
// before those of Round<T> were known.
static void setMembers(mlir::rlc::ActionTemplate action)
{
	using namespace mlir::rlc;
	auto frame = action.getFunction().getClassType();
	auto& templates = templatesOf(frame);
	// substituting can write more of them
	for (size_t i = 0; i < templates.withoutMembers.size(); i++)
	{
		auto type = mlir::cast<ClassType>(templates.withoutMembers[i]);
		if (type.getName() != frame.getName() or type.isInitialized())
			continue;
		TypeSubstitution substitution(
				frame.getExplicitTemplateParameters(),
				type.getExplicitTemplateParameters());
		substitution.apply(frame);
	}
}

// The template action functions that action names, in types or in calls.
static void collectUsed(
		mlir::rlc::ActionTemplate action,
		const llvm::StringMap<mlir::rlc::ActionTemplate>& byFunction,
		const llvm::StringMap<mlir::rlc::ActionTemplate>& byFrame,
		llvm::SetVector<mlir::Operation*>& out)
{
	using namespace mlir::rlc;
	auto add = [&](const llvm::StringMap<ActionTemplate>& names,
								 llvm::StringRef name) {
		if (auto found = names.find(name);
				found != names.end() and found->second != action)
			out.insert(found->second);
	};
	auto addTypes = [&](auto element) {
		if (not element)
			return;
		element.walk([&](ScalarUseType use) { add(byFrame, use.getReadType()); });
		element.walk([&](ClassType use) { add(byFrame, use.getName()); });
	};
	action.walk([&](mlir::Operation* op) {
		// a variable can have the name of an action
		if (auto call = mlir::dyn_cast<CallOp>(op))
			if (auto callee = call.getCallee().getDefiningOp<UnresolvedReference>())
				if (auto found = byFunction.find(callee.getName());
						found != byFunction.end())
					out.insert(found->second);
		for (auto type : op->getResultTypes())
			addTypes(type);
		addTypes(op->getAttrDictionary());
	});
}

mlir::LogicalResult mlir::rlc::typeCheckActionTemplates(mlir::ModuleOp module)
{
	llvm::StringMap<ActionTemplate> byFunction;
	llvm::StringMap<ActionTemplate> byFrame;
	llvm::SmallVector<ActionTemplate> actions(module.getOps<ActionTemplate>());
	for (auto action : actions)
	{
		byFunction[action.getFunction().getUnmangledName()] = action;
		byFrame[action.getFunction().getClassType().getName()] = action;
		// the one written in its declaration has parameters without traits
		auto& templates = templatesOf(module.getContext());
		for (auto declaration : module.getOps<ClassDeclaration>())
			if (declaration->hasAttr(actionTemplateFrameAttr) and
					declaration.getName() ==
							action.getFunction().getClassType().getName())
				templates.withoutMembers.push_back(declaration.getType());
	}

	enum class State
	{
		inProgress = 1,
		done
	};
	llvm::DenseMap<mlir::Operation*, State> states;
	std::function<mlir::LogicalResult(ActionTemplate)> check =
			[&](ActionTemplate action) -> mlir::LogicalResult {
		if (auto found = states.find(action); found != states.end())
			return found->second == State::done
								 ? mlir::success()
								 : logError(
											 action,
											 "Found recursive call path involving Action "
											 "Declaration. This is not allowed since would "
											 "actions frame of infinite size");
		states[action] = State::inProgress;
		llvm::SetVector<mlir::Operation*> used;
		collectUsed(action, byFunction, byFrame, used);
		for (auto* other : used)
			if (check(mlir::cast<ActionTemplate>(other)).failed())
				return mlir::failure();
		if (not detail::typeCheckAction(action.getFunction()))
			return mlir::failure();
		if (validateStorageQualifiers(action.getFunction()).failed())
			return mlir::failure();
		setMembers(action);
		declareMoves(action);
		states[action] = State::done;
		return mlir::success();
	};
	for (auto action : actions)
		if (check(action).failed())
			return mlir::failure();
	return mlir::success();
}

std::optional<std::string> mlir::rlc::unmetTraitOf(ActionInstance instance)
{
	auto module = instance->getParentOfType<mlir::ModuleOp>();
	auto action = findActionTemplate(module, instance.getTemplateName());
	ModuleBuilder builder(module);
	// only the caller knows whether it is an error
	mlir::ScopedDiagnosticHandler silence(
			module.getContext(), [](mlir::Diagnostic&) { return mlir::success(); });
	for (auto [type, argument] : llvm::zip(
					 action.getTemplateParameters().getAsValueRange<mlir::TypeAttr>(),
					 instance.getShugarizedTypes()))
	{
		auto trait = mlir::cast<TemplateParameterType>(type).getTrait();
		if (trait and trait
											.typeRespectsTrait(
													instance.getLoc(),
													removeCompileTimeShugar(argument.getType()),
													builder.getSymbolTable())
											.failed())
			return prettyType(argument.getType()) + " does not implement the trait " +
						 prettyTrait(trait);
	}
	return std::nullopt;
}

mlir::LogicalResult mlir::rlc::checkActionInstanceTraits(mlir::ModuleOp module)
{
	for (auto instance : module.getOps<ActionInstance>())
		if (auto unmet = unmetTraitOf(instance))
			return logError(instance, *unmet);
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::checkActionTemplateCopies(mlir::Operation* root)
{
	if (templatesOf(root->getContext()).functions.empty())
		return mlir::success();
	auto result = root->walk([&](mlir::Operation* op) {
		auto isMissing = [&](mlir::Type type) {
			bool missing = false;
			type.walk([&](ClassType cls) {
				if (missing or not lacksActionTemplateCopy(cls))
					return;
				missing = true;
				emitMissingActionTemplateCopy(op->getLoc(), cls);
			});
			return missing;
		};
		for (auto type : op->getResultTypes())
			if (isMissing(type))
				return mlir::WalkResult::interrupt();
		for (auto& region : op->getRegions())
			for (auto& block : region)
				for (auto type : block.getArgumentTypes())
					if (isMissing(type))
						return mlir::WalkResult::interrupt();
		return mlir::WalkResult::advance();
	});
	return mlir::failure(result.wasInterrupted());
}

mlir::Value mlir::rlc::resolveActionTemplatePart(
		FunctionOp part, mlir::FunctionType signature)
{
	auto name = part.getUnmangledName();
	bool isMain = part.getFunctionType().getNumResults() == 1 and
								isActionTemplateFrame(part.getFunctionType().getResult(0));
	auto frame = isMain ? signature.getResult(0) : signature.getInput(0);
	for (auto fun :
			 part->getParentOfType<mlir::ModuleOp>().getOps<ActionFunction>())
	{
		if (fun.getClassType() != frame)
			continue;
		if (isMain)
			return fun.getResult();
		if (part.getFunctionType().getNumResults() == 1)
			return fun.getIsDoneFunction();
		for (auto [index, statement] : numberedActionStatements(fun))
			if (statement.getName() == name)
				return fun.getActions()[index];
	}
	return nullptr;
}
