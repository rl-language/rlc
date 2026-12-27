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
#include "rlc/dialect/OverloadResolver.hpp"

#include "TemplateArguments.hpp"
#include "rlc/dialect/Dialect.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/TypeSubstitution.hpp"

mlir::rlc::TypeSubstitution mlir::rlc::OverloadResolver::deduceInstantiation(
		mlir::Location callPoint,
		mlir::FunctionType generic,
		mlir::FunctionType concrete)
{
	llvm::DenseMap<mlir::rlc::TemplateParameterType, mlir::Type> deductions;
	for (auto [first, second] :
			 llvm::zip(generic.getInputs(), concrete.getInputs()))
		deduceSubstitutions(callPoint, deductions, first, second).succeeded();
	if (generic.getNumResults() != 0)
		deduceSubstitutions(
				callPoint, deductions, generic.getResult(0), concrete.getResult(0))
				.succeeded();
	return mlir::rlc::TypeSubstitution(deductions);
}

mlir::LogicalResult mlir::rlc::OverloadResolver::deduceSubstitutions(
		mlir::Location callPoint,
		llvm::DenseMap<mlir::rlc::TemplateParameterType, mlir::Type>& substitutions,
		mlir::Type calleeArgument,
		mlir::Type callSiteArgument)
{
	if (auto casted = mlir::dyn_cast<mlir::rlc::FrameType>(calleeArgument))
		return deduceSubstitutions(
				callPoint, substitutions, casted.getUnderlying(), callSiteArgument);
	if (auto casted = mlir::dyn_cast<mlir::rlc::ContextType>(calleeArgument))
		return deduceSubstitutions(
				callPoint, substitutions, casted.getUnderlying(), callSiteArgument);
	// if the called function argument is not a template, you must provide exactly
	// that argumen of course.
	if (mlir::rlc::isTemplateType(calleeArgument, isTemplate).failed())
		return mlir::success(callSiteArgument == calleeArgument);

	// what a function of a template parameter returns is not known yet, but it
	// is the same type wherever it is written the same way
	if (mlir::isa<mlir::rlc::TypeCallType>(calleeArgument) and
			calleeArgument == callSiteArgument)
		return mlir::success();

	if (auto templateParameter =
					mlir::dyn_cast<mlir::rlc::TemplateParameterType>(calleeArgument))
	{
		// known already, with its trait
		if (auto iter = substitutions.find(templateParameter);
				iter != substitutions.end())
			return mlir::success(iter->second == callSiteArgument);

		if (templateParameter.getTrait() != nullptr and
				templateParameter.getTrait()
						.typeRespectsTrait(callPoint, callSiteArgument, *symbolTable)
						.failed())
			return mlir::failure();

		substitutions[templateParameter] = callSiteArgument;
		return mlir::success();
	}

	if (auto pair =
					std::pair{ mlir::dyn_cast<mlir::rlc::ClassType>(calleeArgument),
										 mlir::dyn_cast<mlir::rlc::ClassType>(callSiteArgument) };
			pair.first and pair.second)
	{
		if (pair.first.getName() != pair.second.getName())
			return mlir::failure();

		auto parameters = pair.first.getExplicitTemplateParameters();
		llvm::SmallVector<mlir::Type> bindings;
		if (!bindTemplateArguments(
						parameters, pair.second.getExplicitTemplateParameters(), bindings))
			return mlir::failure();
		for (auto [index, callee, callsite] :
				 llvm::enumerate(parameters, bindings))
		{
			// Writing the class already assumed that its arguments implement the
			// traits it asks for, even where that is not known yet, as with the
			// K of fun<K> f(Framed<K> x).
			auto parameter =
					mlir::dyn_cast<mlir::rlc::TemplateParameterType>(callee);
			if (parameter and parameter.getTrait() and
					mlir::rlc::classRequires(pair.second, index, parameter.getTrait()))
			{
				auto [iter, inserted] = substitutions.try_emplace(parameter, callsite);
				if (not inserted and iter->second != callsite)
					return mlir::failure();
				continue;
			}
			if (deduceSubstitutions(callPoint, substitutions, callee, callsite)
							.failed())
				return mlir::failure();
		}

		// The concrete members of a pack need not have the same indices as
		// their patterns. All deductions came from the explicit arguments.
		if (!parameters.empty() && isPackParameter(parameters.back()))
			return mlir::success();

		for (auto [callee, callsite] :
				 llvm::zip(pair.first.getMembers(), pair.second.getMembers()))
		{
			if (deduceSubstitutions(
							callPoint, substitutions, callee.getType(), callsite.getType())
							.failed())
				return mlir::failure();
		}
		return mlir::success();
	}

	if (auto pair =
					std::pair{ mlir::dyn_cast<mlir::rlc::ArrayType>(calleeArgument),
										 mlir::dyn_cast<mlir::rlc::ArrayType>(callSiteArgument) };
			pair.first and pair.second)
	{
		// the size is deduced even when it is the same type as the argument's,
		// as when a template passes its own T[N] to a callee that also names
		// its size N: every template parameter of the callee needs a deduction
		if (auto templateParameterCallee =
						mlir::dyn_cast<mlir::rlc::TemplateParameterType>(
								pair.first.getSize()))
		{
			assert(templateParameterCallee.isIntParameter());
			if (auto iter = substitutions.find(templateParameterCallee);
					iter != substitutions.end() and
					iter->second != pair.second.getSize())
				return mlir::failure();
			substitutions[templateParameterCallee] = pair.second.getSize();
		}
		else if (pair.first.getSize() != pair.second.getSize())
			return mlir::failure();
		return deduceSubstitutions(
				callPoint,
				substitutions,
				pair.first.getUnderlying(),
				pair.second.getUnderlying());
	}

	if (auto pair =
					std::pair{
							mlir::dyn_cast<mlir::rlc::OwningPtrType>(calleeArgument),
							mlir::dyn_cast<mlir::rlc::OwningPtrType>(callSiteArgument) };
			pair.first and pair.second)
	{
		return deduceSubstitutions(
				callPoint,
				substitutions,
				pair.first.getUnderlying(),
				pair.second.getUnderlying());
	}

	if (auto pair =
					std::pair{ mlir::dyn_cast<mlir::FunctionType>(calleeArgument),
										 mlir::dyn_cast<mlir::FunctionType>(callSiteArgument) };
			pair.first and pair.second)
	{
		for (auto [callee, callsite] :
				 llvm::zip(pair.first.getInputs(), pair.second.getInputs()))
		{
			if (deduceSubstitutions(callPoint, substitutions, callee, callsite)
							.failed())
				return mlir::failure();
		}
		for (auto [callee, callsite] :
				 llvm::zip(pair.first.getResults(), pair.second.getResults()))
		{
			if (deduceSubstitutions(callPoint, substitutions, callee, callsite)
							.failed())
				return mlir::failure();
		}
		return mlir::success();
	}

	return mlir::failure();
}

mlir::Type mlir::rlc::OverloadResolver::deduceTemplateCallSiteType(
		mlir::Location callPoint,
		mlir::TypeRange callSiteArgumentTypes,
		mlir::FunctionType possibleCallee,
		mlir::TypeRange caleeTemplateArguments)
{
	llvm::DenseMap<mlir::rlc::TemplateParameterType, mlir::Type> substitutions;
	for (auto [callSiteArgument, calleeArgument] :
			 llvm::zip(callSiteArgumentTypes, possibleCallee.getInputs()))
	{
		if (deduceSubstitutions(
						callPoint, substitutions, calleeArgument, callSiteArgument)
						.failed())
			return nullptr;
	}

	for (auto templateParameter : caleeTemplateArguments)
	{
		auto templateArg =
				mlir::dyn_cast<mlir::rlc::TemplateParameterType>(templateParameter);
		if (not templateArg)
			continue;
		if (not substitutions.contains(templateArg))
		{
			return nullptr;
		}
	}

	if (possibleCallee.getNumResults() == 0)
		return mlir::FunctionType::get(
				possibleCallee.getContext(), callSiteArgumentTypes, mlir::TypeRange());

	auto resultType = possibleCallee.getResult(0);
	if (auto casted =
					mlir::dyn_cast<mlir::rlc::TemplateParameterType>(resultType))
	{
		assert(substitutions.find(casted) != substitutions.end());
		resultType = substitutions[casted];
	}
	else if (isTemplateType(resultType).succeeded())
		resultType = mlir::rlc::TypeSubstitution(substitutions).apply(resultType);

	return mlir::FunctionType::get(
			possibleCallee.getContext(),
			callSiteArgumentTypes,
			mlir::TypeRange(resultType));
}

static int argScore(mlir::Type calleArgType, mlir::Type callsiteArgType)
{
	if (calleArgType == callsiteArgType)
		return 10;

	if (auto calleCasted = mlir::dyn_cast<mlir::rlc::ClassType>(calleArgType))
	{
		auto callsiteCasted = mlir::dyn_cast<mlir::rlc::ClassType>(callsiteArgType);
		if (calleCasted.getName() == callsiteCasted.getName())
			return 1;
	}

	return 0;
}

static int getOverloadScore(mlir::Value overload, mlir::TypeRange arguments)
{
	auto casted = mlir::cast<mlir::FunctionType>(overload.getType());

	int toReturn = 0;

	for (auto [calleArgType, callSiteArgType] :
			 llvm::zip(casted.getInputs(), arguments))
	{
		toReturn += argScore(calleArgType, callSiteArgType);
	}

	return toReturn;
}

static void sortTemplatesOverloads(
		llvm::SmallVector<mlir::Value>& templates, mlir::TypeRange arguments)
{
	llvm::DenseMap<void*, int> score;

	for (auto overload : templates)
	{
		score[overload.getAsOpaquePointer()] =
				getOverloadScore(overload, arguments);
	}

	llvm::sort(
			templates, [&](const mlir::Value& first, const mlir::Value& second) {
				return score.at(first.getAsOpaquePointer()) >
							 score.at(second.getAsOpaquePointer());
			});
}

static mlir::Value findBestMatch(
		mlir::ValueRange candidates,
		mlir::TypeRange arguments,
		mlir::DenseMap<mlir::Type, bool>& isTemplateTypeCache)
{
	llvm::SmallVector<mlir::Value> nonTemplates;
	llvm::SmallVector<mlir::Value> templates;

	for (auto candidate : candidates)
	{
		if (mlir::rlc::isTemplateType(candidate.getType(), isTemplateTypeCache)
						.succeeded())
			templates.push_back(candidate);
		else
			nonTemplates.push_back(candidate);
	}

	if (nonTemplates.size() > 1)
		return nullptr;

	if (nonTemplates.size() == 1)
		return nonTemplates[0];

	sortTemplatesOverloads(templates, arguments);

	return templates[0];
}

llvm::ArrayRef<mlir::Value> mlir::rlc::OverloadResolver::candidates(
		llvm::StringRef name, bool isMemberCall) const
{
	// in x.name() a variable called name does not hide the function
	if (isMemberCall)
		return symbolTable->getIf(name, [](mlir::Value value) {
			return mlir::isa<mlir::FunctionType>(value.getType());
		});
	return symbolTable->get(name);
}

mlir::Value mlir::rlc::OverloadResolver::findOverload(
		mlir::Location callPoint,
		bool isMemberCall,
		llvm::StringRef name,
		mlir::TypeRange arguments)
{
	llvm::SmallVector<mlir::Value> matching =
			findOverloads(callPoint, isMemberCall, name, arguments);

	if (not matching.empty())
		if (auto value = findBestMatch(matching, arguments, isTemplate))
			return value;

	if (errorEmitter and matching.empty() and
			mlir::rlc::emitErrorIfDeferred(errorEmitter, name))
		return nullptr;

	if (errorEmitter)
	{
		std::string error;
		llvm::raw_string_ostream stream(error);
		stream << "Could not find matching function " << name << "(";
		size_t index = 1;
		for (auto argument : arguments)
		{
			stream << prettyType(argument);
			if (index != arguments.size())
				stream << ",";
			index++;
		}
		stream << ")";
		stream.flush();

		auto _ = logError(errorEmitter, error);
	}

	for (auto candidate : candidates(name, isMemberCall))
	{
		if (not mlir::isa<mlir::FunctionType>(candidate.getType()))
			continue;
		if (errorEmitter and candidate.getDefiningOp())
			auto _ = logRemark(
					candidate.getDefiningOp(),
					("Candidate: " + prettyType(candidate.getType())));
	}
	return nullptr;
}

static bool locsAreInSameFile(mlir::Location l, mlir::Location r)
{
	auto casted1 = mlir::cast<mlir::FileLineColLoc>(l);
	auto catsed2 = mlir::cast<mlir::FileLineColLoc>(r);
	return casted1.getFilename() == catsed2.getFilename();
}

static llvm::SmallVector<mlir::Type, 2> templateArguments(mlir::Operation* op)
{
	llvm::SmallVector<mlir::Type, 2> toReturn;
	// a function received as an argument is not defined by an operation
	auto function = llvm::dyn_cast_or_null<mlir::rlc::FunctionOp>(op);
	if (!function)
		return toReturn;
	for (auto parameter : function.getTemplateParameters())
	{
		toReturn.push_back(mlir::cast<mlir::TypeAttr>(parameter).getValue());
	}
	return toReturn;
}

// A variable or an argument that holds a function. Its type can name template
// parameters of the function around it, but it is not a template itself.
static bool holdsFunction(mlir::Value value)
{
	return mlir::isa<mlir::BlockArgument>(value) or
				 value.getDefiningOp<mlir::rlc::DeclarationStatement>();
}

// Whether a parameter can be seen to not accept an argument without deducing
// template parameters. The implicit functions have one overload for each type,
// so nearly all of the overloads of assign, init and drop end here.
static bool cannotMatch(mlir::Type parameter, mlir::Type argument)
{
	while (true)
	{
		if (auto frame = mlir::dyn_cast<mlir::rlc::FrameType>(parameter))
			parameter = frame.getUnderlying();
		else if (auto context = mlir::dyn_cast<mlir::rlc::ContextType>(parameter))
			parameter = context.getUnderlying();
		else
			break;
	}
	if (parameter == argument)
		return false;
	if (auto expected = mlir::dyn_cast<mlir::rlc::ClassType>(parameter))
	{
		auto given = mlir::dyn_cast<mlir::rlc::ClassType>(argument);
		return not given or expected.getName() != given.getName();
	}
	if (mlir::isa<mlir::rlc::ArrayType>(parameter))
		return not mlir::isa<mlir::rlc::ArrayType>(argument);
	return mlir::isa<
			mlir::rlc::AlternativeType,
			mlir::rlc::IntegerType,
			mlir::rlc::FloatType,
			mlir::rlc::BoolType>(parameter);
}

llvm::SmallVector<mlir::Value, 2> mlir::rlc::OverloadResolver::findOverloads(
		mlir::Location callPoint,
		bool isMemberCall,
		llvm::StringRef name,
		mlir::TypeRange arguments)
{
	llvm::SmallVector<mlir::Value, 2> matching;
	for (auto candidate : candidates(name, isMemberCall))
	{
		auto casted = mlir::dyn_cast<mlir::FunctionType>(candidate.getType());
		if (not casted)
			continue;

		if (casted.getNumInputs() != arguments.size())
			continue;

		if (llvm::any_of(
						llvm::zip(casted.getInputs(), arguments), [](auto pair) {
							return cannotMatch(std::get<0>(pair), std::get<1>(pair));
						}))
			continue;

		if (name.starts_with("_") and
				not locsAreInSameFile(candidate.getLoc(), callPoint))
			continue;

		if (holdsFunction(candidate))
		{
			if (mlir::TypeRange(casted.getInputs()) == arguments)
				matching.push_back(candidate);
			continue;
		}

		if (auto casted = candidate.getDefiningOp<mlir::rlc::FunctionOp>())
		{
			// the functions the compiler declares for enums are called either way
			if (casted.getIsMemberFunction() != isMemberCall and
					not casted->hasAttr("enum_method"))
				continue;
		}

		if (deduceTemplateCallSiteType(
						callPoint,
						arguments,
						mlir::cast<mlir::FunctionType>(candidate.getType()),
						templateArguments(candidate.getDefiningOp())) != nullptr)
		{
			matching.push_back(candidate);
		}
	}
	return matching;
}

mlir::Value mlir::rlc::OverloadResolver::instantiateOverload(
		mlir::IRRewriter& rewriter,
		bool isMemberCall,
		mlir::Location loc,
		llvm::StringRef name,
		mlir::TypeRange arguments)
{
	auto [overload, instantiated] =
			resolveInstance(loc, isMemberCall, name, arguments);
	if (not overload)
		return overload;
	if (holdsFunction(overload) or
			isTemplateType(overload.getType(), isTemplate).failed())
		return overload;

	return rewriter.create<mlir::rlc::TemplateInstantiationOp>(
			loc, instantiated, overload);
}

std::pair<mlir::Value, mlir::FunctionType>
mlir::rlc::OverloadResolver::resolveInstance(
		mlir::Location loc,
		bool isMemberCall,
		llvm::StringRef name,
		mlir::TypeRange arguments)
{
	auto overload = findOverload(loc, isMemberCall, name, arguments);
	if (not overload)
		return { overload, nullptr };
	if (holdsFunction(overload))
		return { overload, mlir::cast<mlir::FunctionType>(overload.getType()) };

	auto instantiated = deduceTemplateCallSiteType(
			loc,
			arguments,
			mlir::cast<mlir::FunctionType>(overload.getType()),
			templateArguments(overload.getDefiningOp()));
	return { overload, mlir::cast_or_null<mlir::FunctionType>(instantiated) };
}
