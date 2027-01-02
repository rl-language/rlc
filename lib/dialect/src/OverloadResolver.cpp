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
#include "rlc/dialect/TemplateActions.hpp"
#include "rlc/dialect/TypeSubstitution.hpp"

mlir::rlc::TypeSubstitution mlir::rlc::OverloadResolver::deduceInstantiation(
		mlir::Location callPoint,
		mlir::FunctionType generic,
		mlir::FunctionType concrete,
		mlir::ArrayAttr parameters,
		mlir::ArrayAttr templateArguments)
{
	if (templateArguments and not templateArguments.empty())
	{
		mlir::rlc::TypeSubstitution result;
		for (auto [parameter, argument] : llvm::zip_equal(
						 parameters.getAsValueRange<mlir::TypeAttr>(),
						 templateArguments.getAsValueRange<mlir::TypeAttr>()))
			result.add(parameter, argument);
		return result;
	}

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
		// DraftRound is an argument of fun<T> f(Round<T> x)
		pair.second = actionTemplateOriginal(pair.second);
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
		// the same is true of a frame, whose members are not always known yet
		if (isActionTemplateFrame(pair.first))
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

static llvm::SmallVector<mlir::rlc::TemplateParameterType, 2> parametersOf(
		mlir::Value candidate)
{
	llvm::SmallVector<mlir::rlc::TemplateParameterType, 2> result;
	// a function received as an argument is not defined by an operation
	auto function = candidate.getDefiningOp<mlir::rlc::FunctionOp>();
	if (not function)
		return result;
	for (auto type :
			 function.getTemplateParameters().getAsValueRange<mlir::TypeAttr>())
		if (auto parameter = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(type))
			result.push_back(parameter);
	return result;
}

// The parameters of a method start with those of its class, which the object it
// is called on tells. They are not written in the call.
static size_t parametersOfClass(mlir::Value candidate)
{
	auto function = candidate.getDefiningOp<mlir::rlc::FunctionOp>();
	if (not function)
		return 0;
	auto count =
			function->getAttrOfType<mlir::IntegerAttr>("class_template_parameters");
	return count ? count.getInt() : 0;
}

llvm::SmallVector<mlir::Type, 2>
mlir::rlc::OverloadResolver::writableParameters(mlir::Value function)
{
	auto parameters = parametersOf(function);
	return { parameters.begin() + parametersOfClass(function), parameters.end() };
}

// A variable or an argument that holds a function. Its type can name template
// parameters of the function around it, but it is not a template itself.
static bool holdsFunction(mlir::Value value)
{
	return mlir::isa<mlir::BlockArgument>(value) or
				 value.getDefiningOp<mlir::rlc::DeclarationStatement>();
}

bool mlir::rlc::OverloadResolver::isTemplateFunction(mlir::Value function)
{
	if (holdsFunction(function))
		return false;
	// a parameter that is only used in the body does not show in the type
	return isTemplateType(function.getType(), isTemplate).succeeded() or
				 not parametersOf(function).empty();
}

std::optional<mlir::rlc::OverloadResolver::Deductions>
mlir::rlc::OverloadResolver::bindWritten(
		mlir::Location callPoint, mlir::Value candidate)
{
	Deductions result;
	if (written.empty())
		return result;
	auto function = candidate.getDefiningOp<mlir::rlc::FunctionOp>();
	auto parameters = parametersOf(candidate);
	auto own =
			llvm::ArrayRef(parameters).drop_front(parametersOfClass(candidate));
	auto errorPoint = written.front().getLocation().getStart();
	if (own.empty())
	{
		mlir::emitError(errorPoint)
				<< (function ? function.getUnmangledName() : llvm::StringRef("this"))
				<< " is not a template, it takes no template arguments";
		return std::nullopt;
	}
	auto bindings = converter->bindFunctionArguments(
			function.getUnmangledName(),
			llvm::SmallVector<mlir::Type>(own.begin(), own.end()),
			written);
	if (mlir::failed(bindings))
		return std::nullopt;
	for (auto [index, parameter, binding] :
			 llvm::enumerate(own.take_front(bindings->size()), *bindings))
	{
		if (deduceSubstitutions(callPoint, result, parameter, binding).succeeded())
			continue;
		mlir::emitError(written[index].getLocation().getStart())
				<< prettyType(binding) << " is not a "
				<< prettyTrait(parameter.getTrait())
				<< ", so it cannot be an argument of " << function.getUnmangledName();
		return std::nullopt;
	}
	return result;
}

// In fun<Deck<Int> T> f(T deck), the declaration of T tells what the Value of
// trait<Value, T> Deck is for a call as draw(deck).
static bool deduceTraitArguments(
		mlir::rlc::TraitDefinition trait,
		llvm::DenseMap<mlir::rlc::TemplateParameterType, mlir::Type>& deductions)
{
	using namespace mlir::rlc;
	auto parameters = trait.getMetaType().getTemplateParameters();
	if (parameters.size() == 1)
		return true;
	auto self = mlir::dyn_cast_or_null<TemplateParameterType>(
			deductions.lookup(mlir::cast<TemplateParameterType>(parameters.back())));
	if (not self or not self.getTrait() or
			self.getTrait().getName() != trait.getMetaType().getName())
		return true;
	return llvm::all_of(
			llvm::zip(
					parameters.drop_back(),
					self.getTrait().getTemplateParameters().drop_back()),
			[&](auto pair) {
				auto [parameter, argument] = pair;
				auto [known, isNew] = deductions.try_emplace(
						mlir::cast<TemplateParameterType>(parameter), argument);
				return isNew or known->second == argument;
			});
}

mlir::rlc::OverloadResolver::Instance mlir::rlc::OverloadResolver::match(
		mlir::Location callPoint,
		mlir::Value candidate,
		mlir::TypeRange arguments)
{
	auto callee = mlir::cast<mlir::FunctionType>(candidate.getType());
	if (holdsFunction(candidate))
	{
		if (not written.empty() or
				mlir::TypeRange(callee.getInputs()) != arguments)
			return {};
		return { candidate, callee, {} };
	}

	auto trait = candidate.getDefiningOp<TraitDefinition>();
	auto deduceArguments = [&](Deductions& deductions) {
		return llvm::all_of(
							 llvm::zip(callee.getInputs(), arguments),
							 [&](auto pair) {
								 return deduceSubstitutions(
														callPoint,
														deductions,
														std::get<0>(pair),
														std::get<1>(pair))
										 .succeeded();
							 }) and
					 (not trait or deduceTraitArguments(trait, deductions));
	};
	auto parameters = parametersOf(candidate);
	auto isKnown = [&](const Deductions& deductions) {
		return llvm::all_of(parameters, [&](TemplateParameterType parameter) {
			return deductions.contains(parameter);
		});
	};

	Deductions deductions;
	Instance result;
	if (written.empty())
	{
		if (not deduceArguments(deductions) or not isKnown(deductions))
			return {};
	}
	else
	{
		// the caller reports why, if nothing else matches
		mlir::ScopedDiagnosticHandler silence(
				callPoint.getContext(),
				[](mlir::Diagnostic&) { return mlir::success(); });
		auto bound = bindWritten(callPoint, candidate);
		if (not bound)
			return {};
		deductions = std::move(*bound);
		if (not deduceArguments(deductions))
			return {};
		// like the one of a class, a pack nothing is given to is empty
		if (isPackParameter(parameters.back()))
			deductions.try_emplace(
					parameters.back(), TypePackType::get(callPoint.getContext(), {}));
		if (not isKnown(deductions))
			return {};

		// the same instance as the call without them, when that is possible
		Deductions deduced;
		if (not deduceArguments(deduced) or not isKnown(deduced))
			for (auto parameter : parameters)
				result.templateArguments.push_back(deductions.lookup(parameter));
	}

	llvm::SmallVector<mlir::Type, 1> results;
	if (callee.getNumResults() != 0)
	{
		// The function of a trait can return a parameter of the template around
		// the call, as in `if x is Trait<T>`. No argument tells what it is, so it
		// stays.
		results.push_back(callee.getResult(0));
		if (isTemplateType(results[0]).succeeded())
			results[0] = mlir::rlc::TypeSubstitution(deductions).apply(results[0]);
	}
	result.function = candidate;
	result.signature =
			mlir::FunctionType::get(callee.getContext(), arguments, results);
	return result;
}

bool mlir::rlc::OverloadResolver::emitWrittenArgumentsError(
		mlir::Location callPoint,
		llvm::ArrayRef<mlir::Value> candidates,
		size_t argumentsCount)
{
	if (written.empty())
		return false;
	std::optional<std::pair<mlir::Location, std::string>> error;
	for (auto candidate : candidates)
	{
		auto type = mlir::dyn_cast<mlir::FunctionType>(candidate.getType());
		if (not type or type.getNumInputs() != argumentsCount)
			continue;
		std::optional<std::pair<mlir::Location, std::string>> current;
		{
			mlir::ScopedDiagnosticHandler record(
					callPoint.getContext(), [&](mlir::Diagnostic& diagnostic) {
						if (not current)
							current = { diagnostic.getLocation(), diagnostic.str() };
						return mlir::success();
					});
			bindWritten(callPoint, candidate);
		}
		// another candidate accepts them, or has something else against them
		if (not current or (error and error->second != current->second))
			return false;
		error = current;
	}
	if (not error)
		return false;
	mlir::emitError(error->first) << error->second;
	return true;
}

static int argScore(mlir::Type calleArgType, mlir::Type callsiteArgType)
{
	if (calleArgType == callsiteArgType)
		return 10;

	if (auto calleCasted = mlir::dyn_cast<mlir::rlc::ClassType>(calleArgType))
	{
		auto callsiteCasted = mlir::rlc::actionTemplateOriginal(
				mlir::cast<mlir::rlc::ClassType>(callsiteArgType));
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

mlir::Value mlir::rlc::OverloadResolver::findBestMatch(
		mlir::ValueRange candidates, mlir::TypeRange arguments)
{
	llvm::SmallVector<mlir::Value> nonTemplates;
	llvm::SmallVector<mlir::Value> templates;

	for (auto candidate : candidates)
	{
		if (isTemplateFunction(candidate))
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

// For a candidate with parameters that its arguments do not tell, which were not
// written either, how the call must be.
static std::string howToWriteArguments(mlir::Value candidate, size_t written)
{
	auto parameters = parametersOf(candidate);
	auto own = llvm::ArrayRef(parameters).drop_front(parametersOfClass(candidate));
	auto inputs = mlir::cast<mlir::FunctionType>(candidate.getType()).getInputs();
	auto isInInputs = [&](mlir::Type parameter) {
		return llvm::any_of(inputs, [&](mlir::Type input) {
			return input
					.walk([&](mlir::Type type) {
						return type == parameter ? mlir::WalkResult::interrupt()
																		 : mlir::WalkResult::advance();
					})
					.wasInterrupted();
		});
	};
	std::string missing;
	size_t needed = 0;
	for (auto [index, parameter] : llvm::enumerate(own))
	{
		if (index < written or isInInputs(parameter))
			continue;
		missing = parameter.getName().str();
		needed = index + 1;
	}
	if (needed == 0)
		return "";
	std::string result = ", the arguments do not tell what " + missing +
											 " is, so write it in the call: " +
											 candidate.getDefiningOp<mlir::rlc::FunctionOp>()
													 .getUnmangledName()
													 .str() +
											 "<";
	llvm::raw_string_ostream OS(result);
	llvm::interleaveComma(
			own.take_front(needed), OS, [&](mlir::rlc::TemplateParameterType type) {
				OS << type.getName();
			});
	OS << ">(...)";
	return result;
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
		if (auto value = findBestMatch(matching, arguments))
			return value;

	if (errorEmitter and matching.empty() and
			mlir::rlc::emitErrorIfDeferred(errorEmitter, name))
		return nullptr;

	if (errorEmitter and matching.empty() and
			emitWrittenArgumentsError(callPoint, candidates(name, isMemberCall), arguments.size()))
		return nullptr;

	if (errorEmitter)
	{
		std::string error;
		llvm::raw_string_ostream stream(error);
		stream << "Could not find matching function " << name;
		if (not written.empty())
		{
			stream << "<";
			llvm::interleaveComma(written, stream, [&](ShugarizedTypeAttr argument) {
				stream << prettyType(argument.getDisplayType());
			});
			stream << ">";
		}
		stream << "(";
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
		// outside of templates, the copies are the functions to call
		if (candidate.getDefiningOp() and
				candidate.getDefiningOp()->hasAttr(
						mlir::rlc::actionTemplatePartAttr) and
				llvm::none_of(arguments, [](mlir::Type argument) {
					return mlir::rlc::isTemplateType(argument).succeeded();
				}))
			continue;
		if (errorEmitter and candidate.getDefiningOp())
			auto _ = logRemark(
					candidate.getDefiningOp(),
					("Candidate: " + prettyType(candidate.getType()) +
					 howToWriteArguments(candidate, written.size())));
	}
	return nullptr;
}

static bool locsAreInSameFile(mlir::Location l, mlir::Location r)
{
	auto casted1 = mlir::cast<mlir::FileLineColLoc>(l);
	auto catsed2 = mlir::cast<mlir::FileLineColLoc>(r);
	return casted1.getFilename() == catsed2.getFilename();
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
		return not given or expected.getName() !=
														mlir::rlc::actionTemplateOriginal(given).getName();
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

		// A trait constraint brings its requirements into the local scope,
		// even when the trait itself was declared in another file.
		if (not traitLookup and name.starts_with("_") and
				not candidate.getDefiningOp<mlir::rlc::TraitDefinition>() and
				not locsAreInSameFile(candidate.getLoc(), callPoint))
			continue;

		if (auto casted = candidate.getDefiningOp<mlir::rlc::FunctionOp>())
		{
			// the functions the compiler declares for enums and for template
			// actions are called either way
			if (casted.getIsMemberFunction() != isMemberCall and
					not casted->hasAttr("enum_method") and
					not casted->hasAttr(actionTemplatePartAttr))
				continue;
		}

		if (match(callPoint, candidate, arguments).function)
			matching.push_back(candidate);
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
	auto instance = resolveInstance(loc, isMemberCall, name, arguments);
	if (not instance.function or not isTemplateFunction(instance.function))
		return instance.function;

	return rewriter.create<mlir::rlc::TemplateInstantiationOp>(
			loc, instance.signature, instance.function, instance.templateArguments);
}

mlir::rlc::OverloadResolver::Instance
mlir::rlc::OverloadResolver::resolveInstance(
		mlir::Location loc,
		bool isMemberCall,
		llvm::StringRef name,
		mlir::TypeRange arguments)
{
	auto overload = findOverload(loc, isMemberCall, name, arguments);
	if (not overload)
		return {};
	auto instance = match(loc, overload, arguments);
	auto part = overload.getDefiningOp<mlir::rlc::FunctionOp>();
	if (not part or not part->hasAttr(actionTemplatePartAttr) or
			isTemplateType(instance.signature).succeeded())
		return instance;
	// every template parameter is known, so this is the function of a copy
	auto function = resolveActionTemplatePart(part, instance.signature);
	if (function)
		return { function, instance.signature, {} };
	if (errorEmitter)
		emitMissingActionTemplateCopy(
				loc, mlir::cast<mlir::FunctionType>(instance.signature));
	return {};
}
