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
#include "rlc/dialect/SymbolTable.h"

#include <set>

#include "TemplateArguments.hpp"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "FunctionReferences.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Paths.hpp"
#include "rlc/dialect/TemplateActions.hpp"
#include "rlc/dialect/TypeSubstitution.hpp"
#include "rlc/dialect/ValueLiterals.hpp"

static void makeValueTable(mlir::ModuleOp op, mlir::rlc::ValueTable& table)
{
	// a function can be referred to only once its signature is known.
	for (auto fun : op.getOps<mlir::rlc::FunctionOp>())
		if (fun.hasResolvedSignature())
			table.add(fun.getUnmangledName(), fun);
}

static std::string deferredTypeNames(mlir::Operation* deferred)
{
	std::string names;
	auto attr = deferred->getAttrOfType<mlir::ArrayAttr>(
			mlir::rlc::deferredTypeNamesAttr);
	if (not attr)
		return names;
	for (auto name : attr.getAsValueRange<mlir::StringAttr>())
	{
		if (not names.empty())
			names += ", ";
		names += name.str();
	}
	return names;
}

static mlir::rlc::FunctionOp findDeferredFunction(
		mlir::ModuleOp module, llvm::StringRef name)
{
	for (auto fun : module.getOps<mlir::rlc::FunctionOp>())
		if (fun.getUnmangledName() == name and not fun.hasResolvedSignature())
			return fun;
	return nullptr;
}

bool mlir::rlc::emitErrorIfDeferred(mlir::Operation* user, llvm::StringRef name)
{
	auto module = user->getParentOfType<mlir::ModuleOp>();
	if (auto fun = findDeferredFunction(module, name))
	{
		auto _ = mlir::rlc::logError(
				user,
				"Function " + name.str() +
						" cannot be used inside an action because its signature refers "
						"to " +
						deferredTypeNames(fun) +
						", which is not known while actions are type checked");
		auto _2 = mlir::rlc::logRemark(fun, "Declared here");
		return true;
	}

	for (auto global : module.getOps<mlir::rlc::ConstantGlobalOp>())
	{
		if (global.getName() != name or global.hasResolvedType() or
				not global.isInitializedByCall())
			continue;
		auto callee =
				mlir::cast<mlir::FlatSymbolRefAttr>(global.getValues()).getValue();
		auto fun = findDeferredFunction(module, callee);
		if (not fun)
			continue;
		auto _ = mlir::rlc::logError(
				user,
				"Global " + name.str() +
						" cannot be used inside an action because it is initialized by " +
						callee.str() + ", whose signature refers to " +
						deferredTypeNames(fun) +
						", which is not known while actions are type checked");
		auto _2 = mlir::rlc::logRemark(global, "Declared here");
		return true;
	}
	return false;
}

mlir::rlc::ValueTable mlir::rlc::makeValueTable(mlir::ModuleOp op)
{
	mlir::rlc::ValueTable table;
	::makeValueTable(op, table);

	return table;
}

mlir::rlc::TypeTable mlir::rlc::makeTypeTable(mlir::ModuleOp mod)
{
	mlir::rlc::TypeTable table;

	table.add("Int", mlir::rlc::IntegerType::getInt64(mod.getContext()));
	table.add("Byte", mlir::rlc::IntegerType::getInt8(mod.getContext()));
	table.add("Void", mlir::rlc::VoidType::get(mod.getContext()));
	table.add("Float", mlir::rlc::FloatType::get(mod.getContext()));
	table.add("Bool", mlir::rlc::BoolType::get(mod.getContext()));
	table.add(
			"StringLiteral", mlir::rlc::StringLiteralType::get(mod.getContext()));

	for (auto constant : mod.getOps<mlir::rlc::ConstantGlobalOp>())
		if (mlir::isa<mlir::rlc::IntegerType>(constant.getResult().getType()) and
				mlir::isa<mlir::IntegerAttr>(constant.getValues()))
		{
			auto integerType = mlir::rlc::IntegerLiteralType::get(
					constant.getContext(),
					mlir::cast<mlir::IntegerAttr>(constant.getValues())
							.getValue()
							.getSExtValue());
			table.add(
					constant.getName(),
					mlir::rlc::AliasType::get(constant.getName(), integerType));
		}

	for (auto classDecl : mod.getOps<mlir::rlc::ClassDeclaration>())
		table.add(classDecl.getName(), classDecl.getType());

	for (auto traitDefinition : mod.getOps<mlir::rlc::TraitDefinition>())
		table.add(
				traitDefinition.getMetaType().getName(), traitDefinition.getMetaType());

	for (auto usingStatemenet : mod.getOps<mlir::rlc::TypeAliasOp>())
	{
		// an alias can be referred to only once what it names is known.
		if (usingStatemenet->hasAttr(mlir::rlc::deferredTypeNamesAttr))
			continue;
		table.add(
				usingStatemenet.getName(),
				mlir::rlc::AliasType::get(
						usingStatemenet.getName(), usingStatemenet.getAliased()));
	}

	return table;
}

// what checking the values passed to templates needs to know
static mlir::rlc::LiteralLookup makeLiteralLookup(
		mlir::rlc::TypeTable& types, mlir::ModuleOp module)
{
	mlir::rlc::LiteralLookup lookup;
	lookup.type = [&types](llvm::StringRef name) { return types.getOne(name); };
	lookup.enumMembers = [module](mlir::rlc::ClassType cls)
			-> std::optional<llvm::SmallVector<llvm::StringRef, 4>> {
		if (not cls.getExplicitTemplateParameters().empty())
			return std::nullopt;
		mlir::ModuleOp program = module;
		for (auto declaration : program.getOps<mlir::rlc::EnumDeclarationOp>())
		{
			if (declaration.getName() != cls.getName())
				continue;
			llvm::SmallVector<llvm::StringRef, 4> members;
			for (auto field : declaration.getRegion()
														.front()
														.getOps<mlir::rlc::EnumFieldDeclarationOp>())
				members.push_back(field.getName());
			return members;
		}
		return std::nullopt;
	};
	return lookup;
}

// checks the arguments of the value parameters of a template class and
// replaces the literals written for them with the values they hold
static mlir::LogicalResult checkValueArguments(
		llvm::StringRef owner,
		llvm::ArrayRef<mlir::Type> parameters,
		llvm::MutableArrayRef<mlir::Type> bindings,
		mlir::Location errorPoint,
		const mlir::rlc::LiteralLookup& lookup,
		mlir::ModuleOp module)
{
	for (auto [index, pair] : llvm::enumerate(llvm::zip(parameters, bindings)))
	{
		auto& [parameter, binding] = pair;
		auto casted = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(parameter);
		if (not casted or casted.getIsPack())
			continue;
		// those of traits have a prefix, so that they differ from the others
		auto name = casted.getName();
		name.consume_front("TraitType");
		// the type of the value, with the parameters before it replaced by
		// their arguments, as Face[N] in cls<Int N, Face[N] Faces>
		mlir::Type valueType = casted.getValueType();
		if (valueType != nullptr and index != 0)
			valueType = mlir::rlc::TypeSubstitution(
											mlir::TypeRange(parameters.take_front(index)),
											mlir::TypeRange(llvm::ArrayRef<mlir::Type>(
																					bindings.begin(), bindings.end())
																					.take_front(index)))
											.apply(valueType);
		// a constant, as N in const N = 3, is an alias of its value in the
		// types that keep shugar
		mlir::Type value = binding;
		while (auto alias = mlir::dyn_cast<mlir::rlc::AliasType>(value))
			value = alias.getUnderlying();
		bool isValue = mlir::isa<
				mlir::rlc::IntegerLiteralType,
				mlir::rlc::ValueLiteralType,
				mlir::rlc::UncheckedValueLiteralType>(value);
		if (not casted.isValueParameter())
		{
			if (isValue and not mlir::isa<mlir::rlc::IntegerLiteralType>(value))
				return mlir::emitError(errorPoint)
							 << "the parameter " << name << " of "
							 << owner << " expects a type, not the value "
							 << mlir::rlc::prettyType(binding);
			continue;
		}
		// a value parameter of an enclosing template, as in Label<T>
		if (auto forwarded =
						mlir::dyn_cast<mlir::rlc::TemplateParameterType>(binding))
		{
			if (forwarded.getValueType() == valueType)
				continue;
			return mlir::emitError(errorPoint)
						 << "the parameter " << name << " of "
						 << owner << " expects a value of type "
						 << mlir::rlc::prettyType(valueType) << ", not "
						 << forwarded.getName();
		}
		// evaluated later, as in Grid<size(T)>
		if (mlir::isa<mlir::rlc::TypeCallType>(binding))
			continue;
		if (not isValue)
			return mlir::emitError(errorPoint)
						 << "the parameter " << name << " of "
						 << owner << " expects a value of type "
						 << mlir::rlc::prettyType(valueType)
						 << ", not the type " << mlir::rlc::prettyType(binding);
		if (mlir::isa<mlir::FunctionType>(valueType))
		{
			auto raw = mlir::dyn_cast<mlir::rlc::UncheckedValueLiteralType>(value);
			auto name = raw ? mlir::dyn_cast<mlir::rlc::NameLiteralAttr>(raw.getLiteral())
											: mlir::rlc::NameLiteralAttr();
			if (not name)
				return mlir::emitError(errorPoint, "expected a function name");
			auto symbol = mlir::rlc::functionReferenceName(name);
			mlir::rlc::FunctionOp target;
			for (auto fun : module.getOps<mlir::rlc::FunctionOp>())
			{
				if (not mlir::rlc::matchesFunctionReference(fun, name))
					continue;
				if (target)
					return mlir::emitError(errorPoint) << "overloaded function " << symbol
								 << " cannot be a template argument";
				target = fun;
			}
			if (not target)
				return mlir::emitError(errorPoint) << (name.getQualifier().getValue().empty() ?
						"unknown free function " : "unknown member function ") << symbol;
			if (not target.getTemplateParameters().empty())
				return mlir::emitError(errorPoint) << "template function " << symbol
							 << " cannot be a template argument";
			// A unique qualified name identifies the function even before its signature
			// is resolved. Preserve the identifier for formatting and mangling.
			binding = mlir::rlc::ValueLiteralType::get(valueType.getContext(), valueType, name);
			continue;
		}
		auto checked = mlir::rlc::checkValueLiteral(
				errorPoint, valueType, value, lookup);
		if (mlir::failed(checked))
			return mlir::failure();
		// keeps the name of the constant when its value needs no conversion
		if (*checked != value)
			binding = *checked;
	}
	return mlir::success();
}

// the number of elements of a literal written for an array, or nullopt
static std::optional<int64_t> literalLength(mlir::Type literal)
{
	if (auto unchecked = mlir::dyn_cast<mlir::rlc::UncheckedValueLiteralType>(literal))
		if (auto array = mlir::dyn_cast<mlir::ArrayAttr>(unchecked.getLiteral()))
			return array.size();
	if (auto value = mlir::dyn_cast<mlir::rlc::ValueLiteralType>(literal))
		if (auto array = mlir::dyn_cast<mlir::rlc::ArrayType>(value.getValueType()))
			if (auto size =
							mlir::dyn_cast<mlir::rlc::IntegerLiteralType>(array.getSize()))
				return size.getValue();
	return std::nullopt;
}

// The Int parameters that only give the size of a later array parameter, as
// N in cls<Int N, Face[N] Faces>, can be left out: Cell<[a, b]> is
// Cell<2, [a, b]>. Returns the arguments with the sizes added, nullopt when
// none are left out, or failure after an error.
static mlir::FailureOr<std::optional<llvm::SmallVector<mlir::Type>>>
deduceArraySizes(
		mlir::rlc::ClassType cls,
		llvm::ArrayRef<mlir::Type> parameters,
		mlir::TypeRange values,
		mlir::Location errorPoint)
{
	// for each parameter, the later parameter whose array it gives the size of
	llvm::SmallVector<std::optional<size_t>> sizeOf(parameters.size());
	size_t deducible = 0;
	for (auto [index, parameter] : llvm::enumerate(parameters))
	{
		auto size = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(parameter);
		if (not size or not size.isIntParameter() or size.getIsPack())
			continue;
		for (size_t later = index + 1; later < parameters.size(); later++)
		{
			auto array = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(
					parameters[later]);
			if (not array or array.getValueType() == nullptr)
				continue;
			auto arrayType =
					mlir::dyn_cast<mlir::rlc::ArrayType>(array.getValueType());
			if (arrayType and arrayType.getSize() == size)
			{
				sizeOf[index] = later;
				deducible++;
				break;
			}
		}
	}
	if (deducible == 0 or values.size() != parameters.size() - deducible)
		return std::optional<llvm::SmallVector<mlir::Type>>();

	// the written arguments go to the parameters that are not deduced
	llvm::SmallVector<mlir::Type> full(parameters.size());
	auto written = values.begin();
	for (size_t index = 0; index < parameters.size(); index++)
		if (not sizeOf[index])
			full[index] = *written++;

	auto *context = cls.getContext();
	for (size_t index = 0; index < parameters.size(); index++)
	{
		if (not sizeOf[index])
			continue;
		auto length = literalLength(full[*sizeOf[index]]);
		if (not length)
		{
			mlir::emitError(errorPoint)
					<< "cannot deduce the parameter "
					<< mlir::cast<mlir::rlc::TemplateParameterType>(parameters[index])
								 .getName()
					<< " of " << cls.getName()
					<< ", write the array as [...] or give it explicitly";
			return mlir::failure();
		}
		full[index] = mlir::rlc::IntegerLiteralType::get(context, *length);
	}
	return std::optional<llvm::SmallVector<mlir::Type>>(std::move(full));
}

static mlir::Type instantiateTemplate(
		mlir::Type type,
		mlir::TypeRange values,
		mlir::Location errorPoint,
		const mlir::rlc::LiteralLookup& lookup,
		mlir::ModuleOp module)
{
	auto cls = mlir::dyn_cast<mlir::rlc::ClassType>(type);
	bool emptyPack =
			cls && cls.getExplicitTemplateParameters().size() == 1 &&
			mlir::rlc::isPackParameter(cls.getExplicitTemplateParameters().front());
	if (values.empty() && !emptyPack)
	{
		if (auto casted = mlir::dyn_cast<mlir::rlc::ClassType>(type);
				casted and isTemplateType(casted).succeeded())
		{
			mlir::emitError(
					errorPoint,
					"use of template type without explicit template arguments is not "
					"allowed");
			return nullptr;
		}
		return type;
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::TraitMetaType>(type))
	{
		if (casted.getTemplateParameters().size() != values.size() + 1)
		{
			mlir::emitError(
					errorPoint,
					mlir::Twine("Trait explicit instantiation needed ") +
							mlir::Twine((casted.getTemplateParameters().size() - 1)) +
							mlir::Twine(" arguments, but ") + mlir::Twine(values.size()) +
							mlir::Twine(" where provided"));
			return nullptr;
		}
		// the last template parameter of a trait is the type it constrains, which
		// is not provided explicitly
		auto parameters = casted.getTemplateParameters().drop_back();
		llvm::SmallVector<mlir::Type> bindings(values.begin(), values.end());
		if (mlir::failed(checkValueArguments(
						casted.getName(),
						parameters,
						bindings,
						errorPoint,
						lookup,
						module)))
			return nullptr;
		mlir::rlc::TypeSubstitution substitution(parameters, bindings);
		return substitution.apply(casted);
	}

	if (not mlir::isa<mlir::rlc::ClassType>(type))
	{
		mlir::emitError(
				errorPoint,
				"explicit template instantiation on non template class or trait type");
		return nullptr;
	}
	auto parameters = cls.getExplicitTemplateParameters();
	llvm::SmallVector<mlir::Type> deducedValues;
	if (auto deduced = deduceArraySizes(cls, parameters, values, errorPoint);
			mlir::failed(deduced))
		return nullptr;
	else if (deduced->has_value())
	{
		deducedValues = std::move(**deduced);
		values = deducedValues;
	}
	llvm::SmallVector<mlir::Type> bindings;
	if (!mlir::rlc::bindTemplateArguments(parameters, values, bindings))
	{
		if (!parameters.empty() && mlir::rlc::isPackParameter(parameters.back()))
		{
			mlir::emitError(errorPoint)
					<< "expected " << parameters.size() - 1
					<< " fixed arguments followed by a single trailing type pack";
			return nullptr;
		}
		mlir::emitError(
				errorPoint,
				llvm::Twine("Template type has ") + llvm::Twine(parameters.size()) +
						" parameters but " + llvm::Twine(values.size()) +
						" were provided.");
		return nullptr;
	}

	if (mlir::failed(checkValueArguments(
					cls.getName(), parameters, bindings, errorPoint, lookup, module)))
		return nullptr;

	mlir::rlc::TypeSubstitution substitution(parameters, bindings);
	auto result = substitution.apply(cls);
	if (mlir::rlc::lacksActionTemplateCopy(result))
	{
		mlir::rlc::emitMissingActionTemplateCopy(
				errorPoint, mlir::cast<mlir::rlc::ClassType>(result));
		return nullptr;
	}
	return result;
}

// Reports sizes that are not numbers, such as Int[Ring]
static bool checkArraySize(mlir::Type size, mlir::Location location)
{
	using namespace mlir::rlc;
	if (not mlir::isa<
					ClassType,
					ArrayType,
					AlternativeType,
					IntegerType,
					FloatType,
					BoolType>(removeCompileTimeShugar(size)))
		return true;
	mlir::emitError(location)
			<< "The size of an array must be a number, not the type "
			<< prettyType(size);
	return false;
}

static void emitUnknownTypeName(
		mlir::ModuleOp module, mlir::Location location, llvm::StringRef name)
{
	for (auto alias : module.getOps<mlir::rlc::TypeAliasOp>())
	{
		if (alias.getName() != name or
				not alias->hasAttr(mlir::rlc::deferredTypeNamesAttr))
			continue;
		mlir::emitError(location)
				<< name << " cannot be used here because it refers to "
				<< deferredTypeNames(alias)
				<< ", which is not known until actions are type checked";
		mlir::emitRemark(alias.getLoc()) << "Declared here";
		return;
	}
	mlir::emitError(location) << "No known type named " << name;
}

// Converts one of the arguments written for a template. A name that is not a
// type, given to a value parameter, is a member of the enum the parameter
// expects, as in Tint<red>, or a function.
static mlir::Type convertTemplateArgument(
		mlir::TypeConverter& converter,
		mlir::rlc::TypeTable& types,
		mlir::ModuleOp module,
		mlir::Location errorPoint,
		bool deferCompileTimeCalls,
		mlir::Type argument,
		bool isValue)
{
	if (auto name = mlir::dyn_cast<mlir::rlc::ScalarUseType>(argument);
			name and isValue and name.getUnderlying() == nullptr and
			name.getExplicitTemplateParameters().empty() and
			name.getSize() ==
					mlir::rlc::IntegerLiteralType::get(name.getContext(), 0) and
			types.getOne(name.getReadType()) == nullptr)
	{
		auto* context = name.getContext();
		return mlir::rlc::UncheckedValueLiteralType::get(
				context,
				mlir::rlc::NameLiteralAttr::get(
						context,
						mlir::StringAttr::get(context, ""),
						mlir::StringAttr::get(context, name.getReadType())));
	}
	auto parameter = converter.convertType(argument);
	if (not parameter)
		return nullptr;
	if (mlir::rlc::hasUnexpandedPack(parameter) &&
			!mlir::isa<mlir::rlc::UncheckedTemplateParameterType>(argument))
	{
		mlir::emitError(errorPoint, "a type pack must be expanded with ...");
		return nullptr;
	}
	if (auto expansion = mlir::dyn_cast<mlir::rlc::PackExpansionType>(parameter))
	{
		auto pattern = expansion.getPattern();
		bool hasList = false;
		pattern.walk([&](mlir::rlc::TypeCallType call) {
			hasList |= mlir::rlc::isTypeListBuiltin(module, call.getName());
		});
		if (mlir::rlc::isPackParameter(pattern))
			return pattern;
		if (!deferCompileTimeCalls ||
				(!hasList && !mlir::rlc::hasUnexpandedPack(pattern)))
		{
			mlir::emitError(errorPoint, "expected a type pack to expand");
			return nullptr;
		}
	}
	return parameter;
}

// A conversion that fails returns std::nullopt. The converter remembers a null
// type, and would not emit the error again for the same type elsewhere.
static void registerConversions(
		mlir::TypeConverter& converter,
		mlir::rlc::TypeTable& types,
		mlir::Location& errorPoint,
		llvm::SmallVectorImpl<std::string>*& unknownNames,
		mlir::ModuleOp& module,
		bool& deferCompileTimeCalls,
		llvm::DenseMap<mlir::Type, mlir::Type>& evaluatedCalls,
		mlir::rlc::PendingRequirements& pendingRequirements,
		bool deshugarizeAliases = true)
{
	converter.addConversion(
			[&, deshugarizeAliases](
					mlir::rlc::TypeCallType call) -> std::optional<mlir::Type> {
				if (call.getResult() != nullptr)
				{
					if (deshugarizeAliases)
						return converter.convertType(call.getResult());
					return call;
				}

				llvm::SmallVector<mlir::Type, 2> arguments;
				for (auto argument : call.getArguments())
				{
					auto converted = converter.convertType(argument);
					if (not converted)
						return std::nullopt;
					arguments.push_back(converted);
				}

				auto unevaluated = mlir::rlc::TypeCallType::get(
						call.getContext(), call.getName(), arguments, nullptr);
				llvm::SmallVector<mlir::Type, 2> plainArguments;
				for (auto argument : arguments)
					plainArguments.push_back(
							mlir::rlc::removeCompileTimeShugar(argument));
				if (deferCompileTimeCalls)
					return unevaluated;
				bool dependent = llvm::any_of(plainArguments, [](mlir::Type argument) {
					return mlir::rlc::isTemplateType(argument).succeeded();
				});
				auto key = mlir::rlc::TypeCallType::get(
						call.getContext(), call.getName(), plainArguments, nullptr);
				// evaluated when the template is instantiated
				if (dependent)
					return deshugarizeAliases ? mlir::Type(key) : unevaluated;
				auto [cached, notEvaluatedYet] = evaluatedCalls.try_emplace(key);

				if (notEvaluatedYet)
					cached->second = mlir::rlc::evaluateCompileTimeTypeCall(
							module, call.getName(), plainArguments, errorPoint);
				auto result = cached->second;
				if (result == nullptr)
					return std::nullopt;
				if (deshugarizeAliases)
					return result;
				return mlir::rlc::TypeCallType::get(
						call.getContext(), call.getName(), arguments, result);
			});
	converter.addConversion([](mlir::rlc::TemplateParameterType t) { return t; });
	converter.addConversion([](mlir::rlc::TypePackType t) { return t; });
	converter.addConversion([&](mlir::rlc::PackExpansionType t) -> std::optional<mlir::Type> {
		auto pattern = converter.convertType(t.getPattern());
		if (!pattern)
			return std::nullopt;
		return mlir::rlc::PackExpansionType::get(t.getContext(), pattern);
	});
	converter.addConversion([](mlir::rlc::TypeType t) { return t; });
	converter.addConversion(
			[&, deshugarizeAliases](
					mlir::rlc::ScalarUseType use) -> std::optional<mlir::Type> {
				if (use.getUnderlying() != nullptr)
				{
					auto convertedUnderlying = converter.convertType(use.getUnderlying());
					if (not convertedUnderlying)
						return std::nullopt;

					if (auto casted =
									mlir::dyn_cast<mlir::rlc::IntegerLiteralType>(use.getSize()))
					{
						if (casted.getValue() != 0)
							return mlir::rlc::ArrayType::get(
									use.getContext(), convertedUnderlying, casted.getValue());

						return convertedUnderlying;
					}

					auto convertedSize = converter.convertType(use.getSize());
					if (not convertedSize or
							not checkArraySize(convertedSize, errorPoint))
						return std::nullopt;
					return mlir::rlc::ArrayType::get(
							use.getContext(), convertedUnderlying, convertedSize);
				}

				if (use.getReadType() == "Path")
				{
					using namespace mlir::rlc;
					llvm::SmallVector<mlir::Type> steps;
					auto *ctx = use.getContext();
					for (auto raw : use.getExplicitTemplateParameters())
					{
						if (auto literal = mlir::dyn_cast<UncheckedValueLiteralType>(raw);
								literal && !steps.empty() && mlir::isa<mlir::StringAttr>(literal.getLiteral()))
							steps.push_back(ValueLiteralType::get(ctx,
									StringLiteralType::get(ctx), literal.getLiteral()));
						else
						{
							auto step = converter.convertType(raw);
							if (!step)
								return std::nullopt;
							if (mlir::isa<IntegerLiteralType, UncheckedValueLiteralType,
										PackExpansionType, TypePackType>(step))
							{
								mlir::emitError(errorPoint, "expected a type or field name in Path");
								return std::nullopt;
							}
							steps.push_back(step);
						}
					}
					if (steps.empty() || mlir::isa<TypePackType>(steps.front()))
					{
						mlir::emitError(errorPoint, "Path requires a root type");
						return std::nullopt;
					}
					auto path = makePath(steps);
					// A path written in full must exist. One that depends on template
					// parameters may not, since T.x also asks whether T has an x.
					if (steps.size() != 1 and canCheckRequirements(path))
						pendingRequirements.emplace_back(errorPoint, path);
					return path;
				}

				auto valueParameters = [&]() {
					llvm::SmallVector<bool, 4> isValue;
					auto declared = types.getOne(use.getReadType());
					if (auto cls = mlir::dyn_cast_or_null<mlir::rlc::ClassType>(declared))
						for (auto parameter : cls.getExplicitTemplateParameters())
						{
							auto casted =
									mlir::dyn_cast<mlir::rlc::TemplateParameterType>(parameter);
							isValue.push_back(casted and casted.isValueParameter());
						}
					return isValue;
				}();
				llvm::SmallVector<mlir::Type> explicitTemplateParameters;
				for (auto [index, templateParameter] :
						 llvm::enumerate(use.getExplicitTemplateParameters()))
				{
					auto parameter = convertTemplateArgument(
							converter,
							types,
							module,
							errorPoint,
							deferCompileTimeCalls,
							templateParameter,
							index < valueParameters.size() and valueParameters[index]);
					if (not parameter)
						return std::nullopt;
					explicitTemplateParameters.push_back(parameter);
				}

				auto maybeType = types.getOne(use.getReadType());
				if (maybeType == nullptr)
				{
					if (unknownNames != nullptr)
						unknownNames->push_back(use.getReadType().str());
					else
						emitUnknownTypeName(module, errorPoint, use.getReadType());
					return std::nullopt;
				}
				if (auto casted = mlir::dyn_cast<mlir::rlc::AliasType>(maybeType))
				{
					if (not deshugarizeAliases)
						return mlir::rlc::AliasType::get(
								casted.getName(),
								casted.getUnderlying(),
								explicitTemplateParameters);

					maybeType = casted.getUnderlying();
				}
				maybeType = instantiateTemplate(
						maybeType,
						explicitTemplateParameters,
						errorPoint,
						makeLiteralLookup(types, module), module);
				if (maybeType == nullptr)
				{
					return std::nullopt;
				}
				// the conversion that keeps aliases is only for printing
				if (deshugarizeAliases and
						not use.getExplicitTemplateParameters().empty() and
						mlir::rlc::hasRequirements(maybeType))
					pendingRequirements.emplace_back(errorPoint, maybeType);
				// Round<Draft> is DraftRound, but it must be printed as written
				auto cls = mlir::dyn_cast<mlir::rlc::ClassType>(maybeType);
				if (cls and not deshugarizeAliases and
						not use.getExplicitTemplateParameters().empty() and
						cls.getName() != use.getReadType())
					maybeType = mlir::rlc::AliasType::get(
							use.getReadType(), maybeType, explicitTemplateParameters);

				if (auto casted =
								mlir::dyn_cast<mlir::rlc::IntegerLiteralType>(use.getSize()))
				{
					if (casted.getValue() == 0)
						return maybeType;
					return mlir::rlc::ArrayType::get(
							use.getContext(), maybeType, use.getSize());
				}

				auto convertedSize = converter.convertType(use.getSize());
				if (not convertedSize)
					return convertedSize;
				if (not checkArraySize(convertedSize, errorPoint))
					return std::nullopt;

				return mlir::rlc::ArrayType::get(
						use.getContext(), maybeType, convertedSize);
			});
	converter.addConversion(
			[&](mlir::FunctionType use) -> std::optional<mlir::Type> {
				llvm::SmallVector<mlir::Type, 2> types;
				llvm::SmallVector<mlir::Type, 2> outs;

				for (auto subtype : use.getInputs())
				{
					auto converted = converter.convertType(subtype);
					if (not converted)
						return std::nullopt;
					types.push_back(converted);
				}

				for (auto subtype : use.getResults())
				{
					auto converted = converter.convertType(subtype);
					if (not converted)
						return std::nullopt;
					outs.push_back(converted);
				}

				return mlir::FunctionType::get(use.getContext(), types, outs);
			});
	converter.addConversion(
			[&](mlir::rlc::FunctionUseType use) -> std::optional<mlir::Type> {
				llvm::SmallVector<mlir::Type, 2> types;

				for (auto subtype : llvm::drop_end(use.getSubTypes()))
				{
					auto converted = converter.convertType(subtype);
					if (not converted)
						return std::nullopt;
					types.push_back(converted);
				}

				auto converted = converter.convertType(use.getSubTypes().back());
				if (not converted)
					return std::nullopt;

				return mlir::FunctionType::get(use.getContext(), types, { converted });
			});
	converter.addConversion([&](mlir::rlc::ReferenceType t) -> std::optional<mlir::Type> {
		auto converted = converter.convertType(t.getUnderlying());
		if (not converted)
			return std::nullopt;
		return mlir::rlc::ReferenceType::get(t.getContext(), converted);
	});
	converter.addConversion([&](mlir::rlc::FrameType t) -> std::optional<mlir::Type> {
		auto converted = converter.convertType(t.getUnderlying());
		if (not converted)
			return std::nullopt;
		return mlir::rlc::FrameType::get(t.getContext(), converted);
	});
	converter.addConversion([&](mlir::rlc::ContextType t) -> std::optional<mlir::Type> {
		auto converted = converter.convertType(t.getUnderlying());
		if (not converted)
			return std::nullopt;
		return mlir::rlc::ContextType::get(t.getContext(), converted);
	});
	converter.addConversion([](mlir::rlc::IntegerType t) { return t; });
	converter.addConversion([](mlir::rlc::StringLiteralType t) { return t; });
	converter.addConversion([](mlir::rlc::VoidType t) { return t; });
	converter.addConversion([](mlir::rlc::BoolType t) { return t; });
	converter.addConversion([](mlir::rlc::FloatType t) { return t; });
	converter.addConversion([](mlir::rlc::IntegerLiteralType t) { return t; });
	converter.addConversion([](mlir::rlc::ValueLiteralType t) { return t; });
	converter.addConversion(
			[](mlir::rlc::UncheckedValueLiteralType t) { return t; });
	converter.addConversion([&](mlir::rlc::OwningPtrType t) -> std::optional<mlir::Type> {
		auto converted = converter.convertType(t.getUnderlying());
		if (converted == nullptr)
			return std::nullopt;
		return mlir::rlc::OwningPtrType::get(t.getContext(), converted);
	});
	converter.addConversion([&](mlir::rlc::AlternativeType t) -> std::optional<mlir::Type> {
		llvm::SmallVector<mlir::Type, 2> content;
		for (mlir::Type underlying : t.getUnderlying())
		{
			auto converted = converter.convertType(underlying);
			if (converted == nullptr)
				return std::nullopt;
			content.push_back(converted);
		}

		return mlir::rlc::AlternativeType::get(
				t.getContext(), content, t.getName());
	});
	converter.addConversion([&](mlir::rlc::ArrayType t) -> std::optional<mlir::Type> {
		auto converted = converter.convertType(t.getUnderlying());
		if (converted == nullptr)
			return std::nullopt;
		return mlir::rlc::ArrayType::get(t.getContext(), converted, t.getSize());
	});
	converter.addConversion(
			[&](mlir::rlc::ClassType t) -> std::optional<mlir::Type> { return t; });
	converter.addConversion(
			[&](mlir::rlc::UncheckedTemplateParameterType t)
					-> std::optional<mlir::Type> {
				auto written = t.getValueType();
				auto declared = written and not t.getTrait().empty()
														? types.getOne(t.getTrait())
														: mlir::Type();
				if (mlir::isa_and_nonnull<mlir::rlc::TraitMetaType>(declared))
				{
					auto trait = mlir::dyn_cast_or_null<mlir::rlc::TraitMetaType>(
							converter.convertType(written));
					if (not trait)
						return std::nullopt;
					for (auto argument : trait.getTemplateParameters().drop_back())
						if (mlir::rlc::isTemplateType(argument).succeeded())
						{
							mlir::emitError(errorPoint)
									<< "the arguments of the trait "
									<< mlir::rlc::prettyTrait(trait) << " of " << t.getName()
									<< " cannot be template parameters";
							return std::nullopt;
						}
					return mlir::rlc::TemplateParameterType::get(
							t.getContext(), t.getName(), trait, mlir::Type(), t.getIsPack());
				}
				if (written and t.getTrait().empty())
				{
					auto type = converter.convertType(written);
					if (not type)
						return std::nullopt;
					if (not mlir::rlc::isValueLiteralType(
									type, makeLiteralLookup(types, module)))
					{
						mlir::emitError(errorPoint)
								<< "template parameters cannot receive values of type "
								<< mlir::rlc::prettyType(type);
						return std::nullopt;
					}
					// the value is used in expressions too, whose types have no aliases
					return mlir::rlc::TemplateParameterType::get(
							t.getContext(),
							t.getName(),
							nullptr,
							mlir::rlc::removeCompileTimeShugar(type));
				}

				// Function denotes a compile-time reference with no prescribed signature.
				if (t.getTrait() == "Function")
					return mlir::rlc::TemplateParameterType::get(
							t.getContext(), t.getName(), nullptr,
							mlir::FunctionType::get(t.getContext(), {}, {}));
				if (t.getTrait() == "")
					return mlir::rlc::TemplateParameterType::get(
							t.getContext(), t.getName(), nullptr, mlir::Type(), t.getIsPack());

				if (auto maybeType = types.getOne(t.getTrait()))
				{
					if (auto trait = mlir::dyn_cast<mlir::rlc::TraitMetaType>(maybeType))
					{
						auto needed = trait.getTemplateParameters().size() - 1;
						if (needed != 0)
						{
							mlir::emitError(errorPoint)
									<< "the trait " << trait.getName() << " needs " << needed
									<< " argument" << (needed == 1 ? "" : "s") << ", write it as "
									<< mlir::rlc::prettyTrait(trait) << " " << t.getName();
							return std::nullopt;
						}
						return mlir::rlc::TemplateParameterType::get(
								t.getContext(),
								t.getName(),
								trait,
								mlir::Type(),
								t.getIsPack());
					}

					// a type in place of a trait declares a parameter that receives a
					// value of that type
					if (not written and mlir::rlc::isValueLiteralType(
																	maybeType, makeLiteralLookup(types, module)))
						return mlir::rlc::TemplateParameterType::get(
								t.getContext(),
								t.getName(),
								nullptr,
								mlir::rlc::removeCompileTimeShugar(maybeType));

					mlir::emitError(
							errorPoint,
							t.getTrait().str() +
									" is not a trait, it cannot constrain template parameter " +
									t.getName().str());
					return std::nullopt;
				}
				if (auto cls = mlir::rlc::exactlyClass(t.getTrait()); not cls.empty())
				{
					mlir::emitError(errorPoint)
							<< t.getTrait().str()
							<< " can only constrain the parameters of a class and what a "
								 "map gives. Use the class itself as a type here, as in fun<T> "
								 "f("
							<< cls << "<T> x)";
					return std::nullopt;
				}
				// traits can be generated by actions too, so an unknown name is
				// handled like an unknown type name.
				if (unknownNames != nullptr)
					unknownNames->push_back(t.getTrait().str());
				else
					mlir::emitError(
							errorPoint, "No known trait named " + t.getTrait().str());
				return std::nullopt;
			});
}

mlir::rlc::RLCTypeConverter::RLCTypeConverter(mlir::ModuleOp op)
		: types(makeTypeTable(op)),
			loc(op.getLoc()),
			module(op),
			evaluatedCalls(std::make_shared<llvm::DenseMap<mlir::Type, mlir::Type>>()),
			pendingRequirements(std::make_shared<PendingRequirements>())
{
	registerConversions(
			converter,
			types,
			loc,
			unknownNames,
			module,
			deferCompileTimeCalls,
			*evaluatedCalls,
			*pendingRequirements);
	registerConversions(
			shugarizedConverter,
			types,
			loc,
			unknownNames,
			module,
			deferCompileTimeCalls,
			*evaluatedCalls,
			*pendingRequirements,
			false);
}

mlir::FailureOr<llvm::SmallVector<mlir::Type>>
mlir::rlc::RLCTypeConverter::convertFunctionArguments(
		llvm::ArrayRef<mlir::Type> parameters,
		llvm::ArrayRef<ShugarizedTypeAttr> written)
{
	llvm::SmallVector<mlir::Type> result;
	for (auto [index, argument] : llvm::enumerate(written))
	{
		auto parameter =
				index < parameters.size()
						? mlir::dyn_cast<TemplateParameterType>(parameters[index])
						: TemplateParameterType();
		setErrorLocation(argument.getLocation().getStart());
		auto converted = convertTemplateArgument(
				shugarizedConverter,
				types,
				module,
				loc,
				deferCompileTimeCalls,
				argument.getType(),
				parameter and parameter.isValueParameter());
		if (not converted)
			return mlir::failure();
		result.push_back(converted);
	}
	return result;
}

mlir::FailureOr<llvm::SmallVector<mlir::Type>>
mlir::rlc::RLCTypeConverter::bindFunctionArguments(
		llvm::StringRef function,
		llvm::ArrayRef<mlir::Type> parameters,
		llvm::ArrayRef<ShugarizedTypeAttr> written)
{
	auto parameterAt = [&](size_t index) {
		return index < parameters.size()
							 ? mlir::dyn_cast<TemplateParameterType>(parameters[index])
							 : TemplateParameterType();
	};
	llvm::SmallVector<mlir::Type> arguments;
	for (auto [index, argument] : llvm::enumerate(written))
	{
		setErrorLocation(argument.getLocation().getStart());
		auto parameter = parameterAt(index);
		auto converted = convertTemplateArgument(
				converter,
				types,
				module,
				loc,
				deferCompileTimeCalls,
				argument.getType(),
				parameter and parameter.isValueParameter());
		if (not converted)
			return mlir::failure();
		auto plain = converted;
		while (auto alias = mlir::dyn_cast<AliasType>(plain))
			plain = alias.getUnderlying();
		if (parameter and not parameter.isValueParameter() and
				mlir::isa<IntegerLiteralType>(plain))
			return mlir::emitError(loc)
						 << "the parameter " << parameter.getName() << " of " << function
						 << " expects a type, not the value " << prettyType(converted);
		arguments.push_back(converted);
	}
	setErrorLocation(written.front().getLocation().getStart());

	bool variadic = not parameters.empty() and isPackParameter(parameters.back());
	// the parameters that are not written, a pack too, are deduced
	if (written.size() <= parameters.size() - variadic)
		parameters = parameters.take_front(written.size());
	else if (not variadic)
		return mlir::emitError(loc)
					 << function << " has " << parameters.size() << " template parameter"
					 << (parameters.size() == 1 ? "" : "s") << ", but " << written.size()
					 << " arguments were written";

	llvm::SmallVector<mlir::Type> bindings;
	if (not bindTemplateArguments(parameters, arguments, bindings))
		return mlir::emitError(loc)
					 << "a type pack must be the only argument given to the pack "
							"parameter of "
					 << function;
	if (mlir::failed(checkValueArguments(
					function,
					parameters,
					bindings,
					loc,
					makeLiteralLookup(types, module),
					module)))
		return mlir::failure();
	return bindings;
}

mlir::rlc::RLCTypeConverter::RLCTypeConverter(
		mlir::rlc::RLCTypeConverter* parentScopeConverter)
		: types(&parentScopeConverter->types),
			loc(parentScopeConverter->loc),
			unknownNames(parentScopeConverter->unknownNames),
			module(parentScopeConverter->module),
			deferCompileTimeCalls(parentScopeConverter->deferCompileTimeCalls),
			evaluatedCalls(parentScopeConverter->evaluatedCalls),
			pendingRequirements(parentScopeConverter->pendingRequirements)
{
	registerConversions(
			converter,
			types,
			loc,
			unknownNames,
			module,
			deferCompileTimeCalls,
			*evaluatedCalls,
			*pendingRequirements);
	registerConversions(
			shugarizedConverter,
			types,
			loc,
			unknownNames,
			module,
			deferCompileTimeCalls,
			*evaluatedCalls,
			*pendingRequirements,
			false);
}

static llvm::SmallVector<std::pair<int, mlir::rlc::ActionStatement>, 4>
distinctActionStatements(
		mlir::rlc::ActionFunction action, bool keeOnlyFirst = true)
{
	llvm::SmallVector<std::pair<int, mlir::rlc::ActionStatement>, 4> toReturn;
	using ActionKey = std::pair<std::string, std::vector<const void*>>;
	std::map<ActionKey, int> seenActionOverloads;

	const auto add = [&](mlir::rlc::ActionStatement statement) {
		std::vector<const void*> types;
		for (auto type : statement.getResultTypes())
			types.push_back(type.getAsOpaquePointer());

		ActionKey key(statement.getName().str(), types);

		if (seenActionOverloads.contains(key) and keeOnlyFirst)
			return;

		if (not seenActionOverloads.contains(key))
			seenActionOverloads[key] = seenActionOverloads.size();

		toReturn.emplace_back(seenActionOverloads[key], statement);
	};

	// Most of a body are expressions, which hold no statement. Every builder
	// asks this of every action.
	action.walk<mlir::WalkOrder::PreOrder>([&](mlir::Operation* op) {
		if (auto statement = mlir::dyn_cast<mlir::rlc::ActionStatement>(op))
		{
			add(statement);
			return mlir::WalkResult::skip();
		}
		if (mlir::isa<
						mlir::rlc::ExpressionStatement,
						mlir::rlc::DeclarationStatement>(op))
			return mlir::WalkResult::skip();
		return mlir::WalkResult::advance();
	});

	return toReturn;
}

using NumberedStatements =
		llvm::SmallVector<std::pair<int, mlir::rlc::ActionStatement>, 4>;

NumberedStatements mlir::rlc::numberedActionStatements(
		mlir::rlc::ActionFunction function)
{
	return distinctActionStatements(function, false);
}

// Of all the statements of an action, those that distinctActionStatements
// gives by default: the first with each number. Asking for them again would
// visit the whole body of the action.
static NumberedStatements firstOfEach(const NumberedStatements& statements)
{
	NumberedStatements first;
	// the numbers are given in order
	for (auto statement : statements)
		if (statement.first == static_cast<int>(first.size()))
			first.push_back(statement);
	return first;
}

void mlir::rlc::ModuleBuilder::removeActionFromRootTable(mlir::Operation* op)
{
	auto action = mlir::cast<mlir::rlc::ActionFunction>(op);
	getRootTable().erase(
			action.getUnmangledName(), action.getOperation()->getOpResult(0));

	getRootTable().erase("is_done", action.getIsDoneFunction());

	if (action.getActions().empty())
		return;

	using ActionKey = std::pair<std::string, std::vector<const void*>>;
	std::map<ActionKey, int> seenActionOverloads;
	for (auto statement : distinctActionStatements(action))
	{
		auto resultValue = action.getActions()[statement.first];
		getRootTable().erase(statement.second.getName(), resultValue);
	}
}

void mlir::rlc::ModuleBuilder::addActionToRootTable(mlir::Operation* op)
{
	auto action = mlir::cast<mlir::rlc::ActionFunction>(op);
	getRootTable().add(
			action.getUnmangledName(), action.getOperation()->getOpResult(0));

	getRootTable().add("is_done", action.getIsDoneFunction());

	if (action.getActions().empty())
		return;

	using ActionKey = std::pair<std::string, std::vector<const void*>>;
	std::map<ActionKey, int> seenActionOverloads;
	for (auto statement : distinctActionStatements(action))
	{
		auto resultValue = action.getActions()[statement.first];
		getRootTable().add(statement.second.getName(), resultValue);
	}
}

void mlir::rlc::ModuleBuilder::removeAction(mlir::Operation* op)
{
	auto action = mlir::cast<mlir::rlc::ActionFunction>(op);

	auto type = mlir::cast<mlir::rlc::ClassType>(action.getResultTypes()[0]);

	actionToActionType.erase(action.getResult());
	actionTypeToAction.erase(type);
	if (actionDeclToActionStatements.contains(action.getResult()))
		actionDeclToActionStatements.erase(action.getResult());

	if (action.getActions().empty())
		return;

	for (auto statement : distinctActionStatements(action, false))
	{
		auto resultValue = action.getActions()[statement.first];
		actionFunctionResultToActionStement.erase(resultValue);
	}

	for (auto statement : distinctActionStatements(action))
	{
		actionDeclToActionNames.erase(action.getResult());
	}
}

void mlir::rlc::ModuleBuilder::registerAction(mlir::Operation* op)
{
	auto action = mlir::cast<mlir::rlc::ActionFunction>(op);

	// the type found by name for a template has other parameters
	mlir::Type type = action.getClassType();
	if (not getActionTemplate(action))
		type = getConverter().getTypes().getOne(action.getClassType().getName());
	actionToActionType[action.getResult()] = type;
	actionTypeToAction[type] = action.getResult();

	auto statements = distinctActionStatements(action, false);
	for (auto statement : statements)
		actionDeclToActionStatements[action.getResult()].push_back(
				statement.second.getOperation());

	// stuff that we do only if we have already type checked
	if (action.getActions().empty())
		return;

	for (auto statement : statements)
	{
		auto resultValue = action.getActions()[statement.first];
		actionFunctionResultToActionStement[resultValue].push_back(
				statement.second);
	}

	for (auto statement : firstOfEach(statements))
	{
		actionDeclToActionNames[action.getResult()].push_back(
				statement.second.getName().str());
	}
}

void mlir::rlc::ModuleBuilder::registerAllActions()
{
	actionToActionType.clear();
	actionTypeToAction.clear();
	actionDeclToActionStatements.clear();
	actionFunctionResultToActionStement.clear();
	actionDeclToActionNames.clear();
	for (auto action : op.getOps<mlir::rlc::ActionFunction>())
		registerAction(action);
}

mlir::rlc::ModuleBuilder::ModuleBuilder(
		mlir::ModuleOp op, ValueTable* parentSymbolTable)
		: op(op), rewriter(op.getContext())
{
	values.emplace_back(std::make_unique<ValueTable>(parentSymbolTable));
	converter.emplace_back(std::make_unique<RLCTypeConverter>(op));
	if (parentSymbolTable == nullptr)
		::makeValueTable(op, getSymbolTable());
	for (auto trait : op.getOps<mlir::rlc::TraitDefinition>())
	{
		auto result = traits.try_emplace(trait.getMetaType().getName(), trait);
		assert(result.second);
	}

	for (auto global : op.getOps<mlir::rlc::ConstantGlobalOp>())
		if (global.hasResolvedType())
			getSymbolTable().add(global.getName(), global);

	for (auto fun : getSymbolTable().get(
					 mlir::rlc::builtinOperatorName<mlir::rlc::InitOp>()))
	{
		auto casted = fun.getDefiningOp<mlir::rlc::FunctionOp>();
		if (casted and casted.getFunctionType().getNumInputs() == 1 and
				casted.getFunctionType().getNumResults() == 0)
			typeToInitFunction[casted.getArgumentTypes()[0]] = fun;
	}

	for (auto fun : getSymbolTable().get("drop"))
	{
		auto casted = fun.getDefiningOp<mlir::rlc::FunctionOp>();
		if (casted and casted.getFunctionType().getNumInputs() == 1 and
				casted.getFunctionType().getNumResults() == 0)
			typeToDropFunction[casted.getArgumentTypes()[0]] = fun;
	}

	for (auto fun : op.getOps<mlir::rlc::FunctionOp>())
	{
		if (fun.getUnmangledName() ==
						mlir::rlc::builtinOperatorName<mlir::rlc::InitOp>() or
				fun.getUnmangledName() == builtinOperatorName<mlir::rlc::AssignOp>())
			continue;
	}

	for (auto action : op.getOps<mlir::rlc::ActionFunction>())
	{
		if (parentSymbolTable == nullptr)
			addActionToRootTable(action);
		registerAction(action);
	}

	for (auto decl : op.getOps<mlir::rlc::ClassDeclaration>())
		typeTypeDeclaration[decl.getResult().getType()] = decl.getOperation();
}

void mlir::rlc::rememberWrittenTraits(
		mlir::Operation* op,
		mlir::ArrayAttr parameters,
		RLCTypeConverter& converter)
{
	bool found = false;
	llvm::SmallVector<mlir::Attribute> traits;
	for (auto type : parameters.getAsValueRange<mlir::TypeAttr>())
	{
		auto parameter = mlir::dyn_cast<UncheckedTemplateParameterType>(type);
		traits.push_back(mlir::UnitAttr::get(op->getContext()));
		if (not parameter or not parameter.getValueType() or
				parameter.getTrait().empty())
			continue;
		auto checked = converter.shugarizedConvertType(parameter.getValueType());
		if (not checked)
			continue;
		found = true;
		traits.back() = mlir::TypeAttr::get(
				withWrittenLiterals(parameter.getValueType(), checked));
	}
	if (found)
		op->setAttr(
				writtenTraitsAttr, mlir::ArrayAttr::get(op->getContext(), traits));
}

mlir::rlc::TraitDefinition mlir::rlc::ModuleBuilder::getTraitDefinition(
		mlir::rlc::TraitMetaType type)
{
	return traits[type.getName()];
}

mlir::Type mlir::rlc::ModuleBuilder::typeOfAction(mlir::rlc::ActionFunction& f)
{
	assert(actionToActionType.count(f.getResult()) != 0);
	return actionToActionType[f.getResult()];
}

// returns the list of action statements invoked by the body of this action.
llvm::iterator_range<mlir::Operation**>
mlir::rlc::ModuleBuilder::actionStatementsOfAction(
		mlir::rlc::ActionFunction& val)
{
	return actionDeclToActionStatements[val.getResult()];
}

void mlir::rlc::ModuleBuilder::addTraitToAviableOverloads(
		mlir::rlc::TraitMetaType trait)
{
	auto traitDecl = getTraitDefinition(trait);
	for (auto [name, value] :
			 llvm::zip(trait.getRequestedFunctionNames(), traitDecl.getResults()))
	{
		getSymbolTable().add(name, value);
	}
}

static mlir::Operation* emitBuiltinAssign(
		mlir ::rlc::ModuleBuilder& builder,
		mlir::Operation* callSite,
		llvm::StringRef name,
		mlir::ValueRange arguments,
		bool allowImplicitAssigns)
{
	auto argTypes = arguments.getType();
	if (name != mlir::rlc::builtinOperatorName<mlir::rlc::AssignOp>() or
			arguments.size() != 2)
		return nullptr;

	if ((mlir::isa<mlir::rlc::FloatType>(argTypes[0]) or
			 mlir::isa<mlir::rlc::IntegerType>(argTypes[0]) or
			 mlir::isa<mlir::rlc::BoolType>(argTypes[0]) or
			 mlir::isa<mlir::rlc::OwningPtrType>(argTypes[0])) and
			(argTypes[0] == argTypes[1]))
	{
		return builder.getRewriter().create<mlir::rlc::BuiltinAssignOp>(
				callSite->getLoc(), arguments[0], arguments[1]);
	}

	auto overload =
			builder.resolveFunctionCall(callSite, true, name, arguments, false);
	if (overload)
		return builder.getRewriter().create<mlir::rlc::CallOp>(
				callSite->getLoc(), overload, true, arguments);
	if (!allowImplicitAssigns)
		return nullptr;

	return builder.getRewriter().create<mlir::rlc::ImplicitAssignOp>(
			callSite->getLoc(), arguments[0], arguments[1]);
}

static mlir::rlc::CastOp emitCast(
		mlir::IRRewriter& rewriter,
		mlir::Operation* callSite,
		llvm::StringRef name,
		mlir::ValueRange arguments)
{
	auto argTypes = arguments.getType();
	if (name == "byte" and arguments.size() == 1 and
			(mlir::isa<mlir::rlc::FloatType>(argTypes[0]) or
			 mlir::isa<mlir::rlc::IntegerType>(argTypes[0]) or
			 mlir::isa<mlir::rlc::BoolType>(argTypes[0])))
	{
		return rewriter.create<mlir::rlc::CastOp>(
				callSite->getLoc(),
				arguments[0],
				mlir::rlc::IntegerType::getInt8(callSite->getContext()));
	}
	if (name == "int" and arguments.size() == 1 and
			(mlir::isa<mlir::rlc::FloatType>(argTypes[0]) or
			 mlir::isa<mlir::rlc::IntegerType>(argTypes[0]) or
			 mlir::isa<mlir::rlc::BoolType>(argTypes[0])))
	{
		return rewriter.create<mlir::rlc::CastOp>(
				callSite->getLoc(),
				arguments[0],
				mlir::rlc::IntegerType::getInt64(callSite->getContext()));
	}

	if (name == "float" and arguments.size() == 1 and
			(mlir::isa<mlir::rlc::IntegerType>(argTypes[0]) or
			 mlir::isa<mlir::rlc::FloatType>(argTypes[0]) or
			 mlir::isa<mlir::rlc::BoolType>(argTypes[0])))
	{
		return rewriter.create<mlir::rlc::CastOp>(
				callSite->getLoc(),
				arguments[0],
				mlir::rlc::FloatType::get(callSite->getContext()));
	}

	if (name == "bool" and arguments.size() == 1 and
			(mlir::isa<mlir::rlc::FloatType>(argTypes[0]) or
			 mlir::isa<mlir::rlc::BoolType>(argTypes[0]) or
			 mlir::isa<mlir::rlc::IntegerType>(argTypes[0])))
	{
		return rewriter.create<mlir::rlc::CastOp>(
				callSite->getLoc(),
				arguments[0],
				mlir::rlc::BoolType::get(callSite->getContext()));
	}
	return nullptr;
}

mlir::Operation* mlir::rlc::ModuleBuilder::emitCall(
		mlir::Operation* callSite,
		bool isMemberCall,
		llvm::StringRef name,
		mlir::ValueRange arguments,
		bool emitLog,
		bool allowImplicitAssigns,
		llvm::ArrayRef<ShugarizedTypeAttr> templateArguments)
{
	if (templateArguments.empty())
	{
		if (auto maybeCast = emitCast(rewriter, callSite, name, arguments))
			return maybeCast;

		if (auto* maybeCast = emitBuiltinAssign(
						*this, callSite, name, arguments, allowImplicitAssigns))
			return maybeCast;
	}

	auto overload = resolveFunctionCall(
			callSite, isMemberCall, name, arguments, emitLog, templateArguments);

	if (overload == nullptr)
		return nullptr;

	if (not mlir::isa<mlir::FunctionType>(overload.getType()))
	{
		auto _ = logRemark(callSite, "Cannot call non function type");
		return nullptr;
	}

	return rewriter.create<mlir::rlc::CallOp>(
			callSite->getLoc(), overload, isMemberCall, arguments);
}

mlir::Value mlir::rlc::ModuleBuilder::resolveFunctionCall(
		mlir::Operation* callSite,
		bool isMemberCall,
		llvm::StringRef name,
		mlir::ValueRange arguments,
		bool logErrors,
		llvm::ArrayRef<ShugarizedTypeAttr> templateArguments)
{
	mlir::rlc::OverloadResolver resolver(
			getSymbolTable(), logErrors ? callSite : nullptr);
	if (not templateArguments.empty())
		resolver.setTemplateArguments(templateArguments, getConverter());
	// In a template x.f() and f(x) can both call the function f a trait asks for,
	// which its check already allowed. The type that replaces T may only have the
	// other one.
	if (auto fun = callSite->getParentOfType<mlir::rlc::ActionFunction>();
			fun and getActionInstance(fun))
	{
		auto exists = [&](bool isMember) {
			return not resolver
										 .findOverloads(
												 callSite->getLoc(),
												 isMember,
												 name,
												 arguments.getTypes())
										 .empty();
		};
		if (not exists(isMemberCall) and exists(not isMemberCall))
			isMemberCall = not isMemberCall;
	}
	return resolver.instantiateOverload(
			rewriter, isMemberCall, callSite->getLoc(), name, arguments);
}

bool mlir::rlc::ModuleBuilder::isTemplateType(mlir::Type t)
{
	return ::mlir::rlc::isTemplateType(t, isTemplate).succeeded();
}
