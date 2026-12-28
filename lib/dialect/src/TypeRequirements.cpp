#include "rlc/dialect/TypeRequirements.hpp"

#include "TemplateArguments.hpp"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Dialect.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Paths.hpp"
#include "rlc/dialect/TypeSubstitution.hpp"

namespace mlir::rlc
{
	std::string exactlyTrait(llvm::StringRef cls)
	{
		return (exactlyName + "<" + cls + ">").str();
	}

	llvm::StringRef exactlyClass(llvm::StringRef trait)
	{
		if (trait.consume_front(exactlyName) and trait.consume_front("<") and
				trait.consume_back(">"))
			return trait;
		return "";
	}

	mlir::LogicalResult checkExactlyClass(
			mlir::ModuleOp module, llvm::StringRef cls, mlir::Location location)
	{
		for (auto declaration : module.getOps<ClassDeclaration>())
			if (declaration.getName() == cls)
				return mlir::success();
		return mlir::emitError(location) << "No known class named " << cls;
	}

	static RLCDialect& dialectOf(mlir::Type type)
	{
		return *type.getContext()->getLoadedDialect<RLCDialect>();
	}

	static const RLCDialect::ClassRequirements* requirementsOf(mlir::Type type)
	{
		auto cls = mlir::dyn_cast<ClassType>(type);
		if (not cls)
			return nullptr;
		auto& all = dialectOf(type).classRequirements;
		auto iter = all.find(cls.getName());
		return iter == all.end() ? nullptr : &iter->second;
	}

	// calls f with each thing that type asks, after replacing the parameters of
	// its class with its arguments
	template<typename F>
	static bool allRequirements(mlir::Type type, F&& f)
	{
		const auto* requirements = requirementsOf(type);
		if (requirements == nullptr)
			return true;
		llvm::SmallVector<mlir::Type> bindings;
		if (not bindTemplateArguments(
						requirements->parameters,
						mlir::cast<ClassType>(type).getExplicitTemplateParameters(),
						bindings))
			return true;
		TypeSubstitution substitution(requirements->parameters, bindings);
		return llvm::all_of(requirements->required, [&](const auto& required) {
			return f(substitution.apply(required.type), required.trait);
		});
	}

	bool hasRequirements(mlir::Type type)
	{
		if (requirementsOf(type) == nullptr or
				dialectOf(type).satisfiedRequirements.contains(type))
			return false;
		// a parameter constrained by the same trait respects it
		return not allRequirements(
				type, [](mlir::Type argument, mlir::StringAttr trait) {
					if (trait == nullptr)
						return not hasRequirements(argument);
					auto parameter = mlir::dyn_cast<TemplateParameterType>(argument);
					return parameter and parameter.getTrait() and
								 parameter.getTrait().getName() == trait.getValue();
				});
	}

	bool classRequires(mlir::Type type, size_t index, TraitMetaType trait)
	{
		const auto* requirements = requirementsOf(type);
		return requirements != nullptr and
					 llvm::any_of(requirements->required, [&](const auto& required) {
						 return required.trait != nullptr and
										required.trait.getValue() == trait.getName() and
										required.type == requirements->parameters[index];
					 });
	}

	llvm::StringRef requiredTrait(mlir::Type cls, mlir::Type parameter)
	{
		if (const auto* requirements = requirementsOf(cls))
			for (const auto& required : requirements->required)
				if (required.trait != nullptr and required.type == parameter)
					return required.trait.getValue();
		return "";
	}

	bool canCheckRequirements(mlir::Type type)
	{
		if (isTemplateType(type).succeeded())
			return false;
		bool evaluated = true;
		type.walk([&](TypeCallType call) { evaluated &= call.getResult() != nullptr; });
		return evaluated;
	}

	// "Circle is not a Widget"
	static mlir::InFlightDiagnostic missingTrait(
			mlir::Type type, llvm::StringRef trait, mlir::Location location)
	{
		if (auto cls = exactlyClass(trait); not cls.empty())
			trait = cls;
		auto error = mlir::emitError(location);
		error << prettyType(type) << " is not "
					<< (llvm::StringRef("AEIOU").contains(trait.front()) and
									not trait.starts_with("UI")
							? "an "
							: "a ")
					<< trait.str();
		return error;
	}

	static TraitMetaType findTrait(
			mlir::ModuleOp module, mlir::StringAttr name, mlir::Location location)
	{
		for (auto definition : module.getOps<TraitDefinition>())
			if (definition.getMetaType().getName() == name.getValue())
				return definition.getMetaType();
		mlir::emitError(location) << "No known trait named " << name.str();
		return nullptr;
	}

	// Whether type implements the trait called name, or is the class of
	// Exactly<Name>. Remembers the types that respect a trait. Fails, after an
	// error, when there is no such trait.
	static mlir::FailureOr<bool> implements(
			mlir::ModuleOp module,
			mlir::Type type,
			mlir::StringAttr name,
			mlir::Location location,
			ValueTable& table)
	{
		if (auto exact = exactlyClass(name); not exact.empty())
		{
			auto cls = mlir::dyn_cast<ClassType>(type);
			return cls and cls.getName() == exact;
		}
		auto trait = findTrait(module, name, location);
		if (not trait)
			return mlir::failure();
		auto& satisfied = dialectOf(type).satisfiedTraits;
		if (satisfied.contains({ type, trait }))
			return true;
		if (trait.typeRespectsTrait(location, type, table).failed())
			return false;
		satisfied.insert({ type, trait });
		return true;
	}

	static void explain(
			mlir::ModuleOp module,
			mlir::Type type,
			mlir::Type argument,
			mlir::StringAttr trait,
			mlir::Location location)
	{
		missingTrait(argument, trait, location)
				<< ", so it cannot be an argument of "
				<< mlir::cast<ClassType>(type).getName();
		for (auto decl : module.getOps<ClassDeclaration>())
			if (decl.getName() == mlir::cast<ClassType>(type).getName())
			{
				mlir::emitRemark(decl.getLoc()) << "Declared here";
				break;
			}
	}

	// A path asks that each of its fields exists, and that what it indexes is a
	// collection.
	static mlir::LogicalResult checkPath(
			ClassType path, mlir::Location location, ValueTable& table, bool emitErrors)
	{
		auto& satisfied = dialectOf(path).satisfiedRequirements;
		if (satisfied.contains(path))
			return mlir::success();
		std::optional<mlir::ScopedDiagnosticHandler> silencer;
		if (not emitErrors)
			silencer.emplace(path.getContext(), [](mlir::Diagnostic&) {
				return mlir::success();
			});
		llvm::SmallVector<mlir::Type> owners;
		if (walkPath(path, location, owners, table).failed())
			return mlir::failure();
		satisfied.insert(path);
		return mlir::success();
	}

	mlir::LogicalResult checkRequirements(
			mlir::ModuleOp module,
			mlir::Type type,
			mlir::Location location,
			ValueTable& table,
			bool emitErrors)
	{
		if (auto path = asPath(type))
			return checkPath(path, location, table, emitErrors);

		if (requirementsOf(type) == nullptr or
				dialectOf(type).satisfiedRequirements.contains(type))
			return mlir::success();

		bool satisfied = allRequirements(
				type, [&](mlir::Type argument, mlir::StringAttr name) {
					if (name == nullptr)
						return checkRequirements(
											 module, argument, location, table, emitErrors)
								.succeeded();
					llvm::SmallVector<mlir::Type> elements = { argument };
					if (auto pack = mlir::dyn_cast<TypePackType>(argument))
						elements = llvm::to_vector(pack.getElements());
					for (auto element : elements)
					{
						auto result = implements(module, element, name, location, table);
						if (mlir::succeeded(result) and *result)
							continue;
						if (mlir::succeeded(result) and emitErrors)
							explain(module, type, element, name, location);
						return false;
					}
					return true;
				});
		if (satisfied)
			dialectOf(type).satisfiedRequirements.insert(type);
		return mlir::success(satisfied);
	}

	// Checks require, whose type is type once its parameters are known.
	static mlir::LogicalResult check(
			mlir::ModuleOp module,
			RequireOp require,
			mlir::Type type,
			ValueTable& table,
			bool emitErrors = true)
	{
		auto location = require.getLoc();
		auto name = require.getTraitAttr();
		if (name == nullptr)
			return checkRequirements(module, type, location, table, emitErrors);
		auto result = implements(module, type, name, location, table);
		if (mlir::failed(result))
			return mlir::failure();
		if (*result)
			return mlir::success();
		if (emitErrors)
			missingTrait(type, name.getValue(), location)
					<< ", so " << require.getMapAttr().str() << " cannot give it";
		return mlir::failure();
	}

	mlir::LogicalResult collectMapTraits(mlir::ModuleOp module)
	{
		auto& dialect = *module.getContext()->getLoadedDialect<RLCDialect>();
		dialect.mapTraits.clear();
		dialect.satisfiedTraits.clear();
		dialect.checkedResults.clear();
		dialect.checkedMapResults.clear();
		llvm::StringMap<mlir::Location> locations;
		for (auto& op : module.getOps())
		{
			auto name = op.getAttrOfType<mlir::StringAttr>("map_trait");
			if (not name)
				continue;
			mlir::Location location =
					op.getAttrOfType<SourceRangeAttr>("map_trait_range").getStart();
			auto map = op.getAttrOfType<mlir::StringAttr>("map_header");
			if (auto cls = exactlyClass(name); not cls.empty())
			{
				if (checkExactlyClass(module, cls, location).failed())
					return mlir::failure();
			}
			else
			{
				auto trait = findTrait(module, name, location);
				if (not trait)
					return mlir::failure();
				if (trait.getTemplateParameters().size() != 1)
					return mlir::emitError(location)
								 << "the trait of a map must have one parameter, but "
								 << name.str() << " has "
								 << trait.getTemplateParameters().size();
			}
			auto [previous, inserted] =
					dialect.mapTraits.try_emplace(map.getValue(), name);
			if (not inserted and previous->second != name)
			{
				mlir::emitError(location) << "map " << map.str() << " already gives a "
																	<< previous->second.str();
				return mlir::emitRemark(locations.at(map.getValue()))
							 << "Declared here";
			}
			locations.try_emplace(map.getValue(), location);
		}
		return mlir::success();
	}

	void emitRequirements(
			mlir::OpBuilder& builder, PendingRequirements& pending, bool onlyConcrete)
	{
		llvm::DenseSet<mlir::Type> emitted;
		for (auto [location, type] : pending)
		{
			if (onlyConcrete and not canCheckRequirements(type))
				continue;
			if (not emitted.insert(type).second)
				continue;
			markSynthetic(RequireOp::create(builder, location, type));
		}
		pending.clear();
	}

	mlir::LogicalResult checkAndEraseRequirements(
			mlir::ModuleOp module,
			mlir::Operation* root,
			ValueTable& table,
			bool skipBranches,
			llvm::function_ref<void()> onError)
	{
		llvm::SmallVector<RequireOp> found;
		root->walk<mlir::WalkOrder::PreOrder>([&](mlir::Operation* op) {
			if (skipBranches and mlir::isa<IfStatement>(op))
				return mlir::WalkResult::skip();
			if (auto require = mlir::dyn_cast<RequireOp>(op))
				if (canCheckRequirements(require.getRequired()))
					found.push_back(require);
			return mlir::WalkResult::advance();
		});
		auto result = mlir::success();
		for (auto require : found)
		{
			auto type = require.getRequired();
			auto& reported = dialectOf(type).reportedRequirements;
			bool known = reported.contains(type) and not skipBranches and
									 not require.getTraitAttr();
			if (known or check(module, require, type, table).failed())
			{
				result = mlir::failure();
				if (not known)
					onError();
				reported.insert(type);
			}
			// the rules of a map are evaluated again after this
			if (not require->getParentOfType<CompileTimeFunctionOp>())
				require->erase();
		}
		return result;
	}

	// Checks require for type, or leaves it for later when it could still hold.
	static mlir::LogicalResult checkOrDefer(
			CompileTimeEvaluator& evaluator, RequireOp require, mlir::Type type)
	{
		auto& dialect = dialectOf(type);
		auto name = require.getTraitAttr();
		if (name ? dialect.checkedMapResults.contains({ type, name })
						 : dialect.satisfiedRequirements.contains(type))
			return mlir::success();
		if (not canCheckRequirements(type))
			return mlir::success();
		auto module = evaluator.getModule();
		auto& table = evaluator.getSymbolTable();
		if (check(module, require, type, table, false).succeeded())
		{
			if (name)
				dialect.checkedMapResults.insert({ type, name });
			return mlir::success();
		}
		// While some signatures are not known, such as those that use the types
		// generated by actions, a missing function may appear later. The
		// assumption is checked after that.
		for (auto fun : module.getOps<FunctionOp>())
			if (not fun.hasResolvedSignature())
			{
				mlir::OpBuilder builder(module.getContext());
				builder.setInsertionPointToEnd(module.getBody());
				markSynthetic(RequireOp::create(
						builder,
						require.getLoc(),
						mlir::TypeAttr::get(type),
						require.getTraitAttr(),
						require.getMapAttr()));
				return mlir::success();
			}
		return check(module, require, type, table);
	}

	// The interpreter and the evaluation of compile time functions arrive here
	// once they know the types.
	mlir::LogicalResult RequireOp::evaluate(CompileTimeEvaluator& evaluator)
	{
		// checkReturnedType does it
		auto* next = getOperation()->getNextNode();
		while (mlir::isa_and_nonnull<RequireOp>(next))
			next = next->getNextNode();
		if (mlir::isa_and_nonnull<ReturnTypeStatement>(next))
			return mlir::success();

		auto type = evaluator.instantiate(getRequired(), getLoc());
		if (mlir::failed(type))
			return mlir::failure();
		return checkOrDefer(evaluator, *this, *type);
	}

	// Checks what require asks of the classes written in type.
	static mlir::LogicalResult checkWrittenClasses(
			CompileTimeEvaluator& evaluator, RequireOp require, mlir::Type type)
	{
		auto cls = mlir::dyn_cast<ClassType>(type);
		if (not cls or dialectOf(type).checkedResults.contains(type))
			return mlir::success();
		for (auto argument : cls.getExplicitTemplateParameters())
			if (checkWrittenClasses(evaluator, require, argument).failed())
				return mlir::failure();
		if (checkOrDefer(evaluator, require, type).failed())
			return mlir::failure();
		dialectOf(type).checkedResults.insert(type);
		return mlir::success();
	}

	mlir::LogicalResult checkReturnedType(
			CompileTimeEvaluator& evaluator,
			ReturnTypeStatement statement,
			mlir::Type result)
	{
		bool checkedClasses = false;
		auto* previous = statement->getPrevNode();
		for (; auto require = mlir::dyn_cast_or_null<RequireOp>(previous);
				 previous = previous->getPrevNode())
		{
			if (require.getTraitAttr())
			{
				if (checkOrDefer(evaluator, require, result).failed())
					return mlir::failure();
				continue;
			}
			if (not checkedClasses and
					checkWrittenClasses(evaluator, require, result).failed())
				return mlir::failure();
			checkedClasses = true;
		}
		return mlir::success();
	}
}	 // namespace mlir::rlc
