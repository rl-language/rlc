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

#include <functional>

#include "Validators.hpp"
#include "TemplateArguments.hpp"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/StringSet.h"
#include "mlir/IR/BuiltinDialect.h"
#include "mlir/Pass/Pass.h"
#include "rlc/dialect/Dialect.h"
#include "rlc/dialect/TypeRequirements.hpp"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/FunctionTypeChecker.hpp"
#include "rlc/dialect/IRBuilder.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Paths.hpp"
#include "rlc/dialect/TemplateActions.hpp"
#include "rlc/dialect/ValueLiterals.hpp"
#include "rlc/dialect/conversion/TypeConverter.h"

static void f(mlir::ModuleOp op, mlir::Value lhs, mlir::Value rhs)
{
	mlir::rlc::IRBuilder builder(op);
}

static mlir::LogicalResult findClassDecls(
		mlir::ModuleOp op, llvm::StringMap<mlir::Operation*>& out)
{
	for (auto& classDecl : op.getOps())
	{
		llvm::StringRef name;
		if (auto casted = mlir::dyn_cast<mlir::rlc::ClassDeclaration>(&classDecl))
			name = casted.getName();
		else if (auto casted = mlir::dyn_cast<mlir::rlc::TypeAliasOp>(&classDecl))
			name = casted.getName();
		else
			continue;

		if (auto prevDef = out.find(name); prevDef != out.end())
		{
			auto _ = mlir::rlc::logError(
					&classDecl, "Multiple definition of class " + name);

			return mlir::rlc::logRemark(prevDef->second, "Previous definition");
		}

		out[name] = &classDecl;
	}

	return mlir::success();
}

static void collectClassUsedTyepNames(
		mlir::Type type, llvm::SmallVector<llvm::StringRef, 2>& out)
{
	if (auto expansion = mlir::dyn_cast<mlir::rlc::PackExpansionType>(type))
		return collectClassUsedTyepNames(expansion.getPattern(), out);
	if (mlir::isa<mlir::rlc::TypePackType>(type))
		return;
	if (auto casted = mlir::dyn_cast<mlir::rlc::ScalarUseType>(type))
	{
		for (auto templ : casted.getExplicitTemplateParameters())
			collectClassUsedTyepNames(templ, out);

		if (casted.getUnderlying() != nullptr)
		{
			collectClassUsedTyepNames(casted.getUnderlying(), out);
			return;
		}
		out.push_back(casted.getReadType());
		return;
	}
	if (auto casted = mlir::dyn_cast<mlir::rlc::FunctionUseType>(type))
	{
		for (auto arg : casted.getSubTypes())
			collectClassUsedTyepNames(arg, out);
		return;
	}
	if (auto casted = mlir::dyn_cast<mlir::rlc::OwningPtrType>(type))
	{
		collectClassUsedTyepNames(casted.getUnderlying(), out);
		return;
	}
	if (auto casted = mlir::dyn_cast<mlir::rlc::AlternativeType>(type))
	{
		for (auto subType : casted.getUnderlying())
			collectClassUsedTyepNames(subType, out);
		return;
	}
	// a literal and a field holding a type, such as `type last`, name no class
	if (mlir::isa<mlir::rlc::IntegerLiteralType, mlir::rlc::TypeType>(type))
		return;
	// a written value names the classes of its fields and the enums of its
	// members
	if (auto casted = mlir::dyn_cast<mlir::rlc::UncheckedValueLiteralType>(type))
	{
		mlir::rlc::collectLiteralTypeNames(casted.getLiteral(), out);
		return;
	}
	if (mlir::isa<mlir::rlc::ValueLiteralType>(type))
		return;
	if (auto casted = mlir::dyn_cast<mlir::rlc::TypeCallType>(type))
	{
		for (auto argument : casted.getArguments())
			collectClassUsedTyepNames(argument, out);
		return;
	}
	llvm_unreachable("unrechable");
}

// Finds the lines act draft_round -> DraftRound = round<Draft> that types
// written in the source need, before any of them is resolved.
class ActionInstancesFinder
{
	public:
	explicit ActionInstancesFinder(mlir::ModuleOp op)
	{
		for (auto action : op.getOps<mlir::rlc::ActionTemplate>())
			frames[action.getFunction().getUnmangledName()] =
					action.getFunction().getClassType().getName();
		if (frames.empty())
			return;
		for (auto alias : op.getOps<mlir::rlc::TypeAliasOp>())
			aliases[alias.getName()] = alias;
		for (auto cls : op.getOps<mlir::rlc::ClassDeclaration>())
			if (not cls.getTemplateParameters().empty())
				templates[cls.getName()] = cls;
		for (auto instance : op.getOps<mlir::rlc::ActionInstance>())
		{
			llvm::SmallVector<mlir::Type, 2> arguments;
			for (auto argument : instance.getShugarizedTypes())
				arguments.push_back(withoutAliases(argument.getType(), {}));
			instances[mlir::rlc::ScalarUseType::get(
					op.getContext(), frameOf(instance), 0, arguments)] = instance;
		}
	}

	// Round, in act draft_round -> DraftRound = round<Draft>
	llvm::StringRef frameOf(mlir::rlc::ActionInstance instance) const
	{
		return frames.lookup(instance.getTemplateName());
	}

	llvm::SmallVector<mlir::Operation*, 2> usedBy(mlir::Type written)
	{
		llvm::SmallVector<mlir::Operation*, 2> found;
		if (instances.empty())
			return found;
		llvm::DenseSet<mlir::Type> visited;
		collect(withoutAliases(written, {}), visited, found);
		return found;
	}

	private:
	using Arguments = llvm::StringMap<mlir::Type>;

	// Replaces the names of aliases, and those of the given template
	// parameters, with what they stand for.
	mlir::Type withoutAliases(mlir::Type type, const Arguments& parameters)
	{
		auto zero = mlir::rlc::IntegerLiteralType::get(type.getContext(), 0);
		mlir::AttrTypeReplacer replacer;
		replacer.addReplacement(
				[&](mlir::rlc::ScalarUseType use)
						-> std::optional<std::pair<mlir::Type, mlir::WalkResult>> {
					auto name = use.getReadType();
					mlir::Type meaning;
					if (use.getUnderlying() and use.getSize() == zero)
						meaning = withoutAliases(use.getUnderlying(), parameters);
					else if (auto found = parameters.find(name);
									 found != parameters.end())
						meaning = found->second;
					else if (auto found = aliases.find(name);
									 found != aliases.end() and expanded.insert(name).second)
					{
						meaning = withoutAliases(found->second.getAliased(), {});
						expanded.erase(name);
					}
					if (not meaning)
						return std::nullopt;
					// Name[3] is an array of what Name stands for
					if (use.getSize() != zero)
						meaning = mlir::rlc::ScalarUseType::get(
								type.getContext(), meaning, "", use.getSize(), {});
					return std::pair{ meaning, mlir::WalkResult::skip() };
				});
		return replacer.replace(type);
	}

	void collect(
			mlir::Type type,
			llvm::DenseSet<mlir::Type>& visited,
			llvm::SmallVector<mlir::Operation*, 2>& found)
	{
		type.walk([&](mlir::rlc::ScalarUseType use) {
			// the size of an array does not matter
			use = mlir::rlc::ScalarUseType::get(
					use.getContext(),
					use.getReadType(),
					0,
					use.getExplicitTemplateParameters());
			if (auto instance = instances.lookup(use))
				found.push_back(instance);
			auto cls = templates.lookup(use.getReadType());
			auto written = use.getExplicitTemplateParameters();
			// one that contains itself is reported later
			if (not cls or visited.size() > 1000 or
					cls.getTemplateParameters().size() != written.size() or
					not visited.insert(use).second)
				return;
			Arguments arguments;
			for (auto [parameter, argument] : llvm::zip(
							 cls.getTemplateParameters().getAsValueRange<mlir::TypeAttr>(),
							 written))
				if (auto unchecked =
								mlir::dyn_cast<mlir::rlc::UncheckedTemplateParameterType>(
										parameter))
					arguments[unchecked.getName()] = argument;
			for (auto field : cls.getMemberFields())
				collect(
						withoutAliases(field.getDeshugarizedType(), arguments),
						visited,
						found);
		});
	}

	llvm::StringMap<llvm::StringRef> frames;
	llvm::StringMap<mlir::rlc::TypeAliasOp> aliases;
	llvm::StringMap<mlir::rlc::ClassDeclaration> templates;
	llvm::DenseMap<mlir::Type, mlir::Operation*> instances;
	llvm::StringSet<> expanded;
};

static mlir::LogicalResult getClassDeclarationSortedByDependencies(
		mlir::ModuleOp op, llvm::SmallVector<mlir::Operation*, 2>& out)
{
	llvm::StringMap<mlir::Operation*> nameToClassDeclaration;
	if (findClassDecls(op, nameToClassDeclaration).failed())
		return mlir::failure();

	std::map<mlir::Operation*, llvm::SmallVector<mlir::Operation*, 2>>
			ClassToUsedEntities;

	for (auto classDecl : op.getOps<mlir::rlc::ClassDeclaration>())
	{
		llvm::SmallVector<mlir::StringRef, 2> names;
		for (auto field : classDecl.getMemberFields())
			collectClassUsedTyepNames(field.getDeshugarizedType(), names);

		// the types of the values received by template parameters, as Palette
		// in cls<Palette P>
		for (auto parameter : classDecl.getTemplateParameters())
		{
			auto unchecked = mlir::cast<mlir::rlc::UncheckedTemplateParameterType>(
					mlir::cast<mlir::TypeAttr>(parameter).getValue());
			if (auto written = unchecked.getValueType())
				collectClassUsedTyepNames(written, names);
			else if (not unchecked.getTrait().getValue().empty())
				names.push_back(unchecked.getTrait().getValue());
		}

		// remove the use of names that refer to the template parameters
		for (auto parameter : classDecl.getTemplateParameters())
		{
			llvm::erase(
					names,
					mlir::cast<mlir::rlc::UncheckedTemplateParameterType>(
							mlir::cast<mlir::TypeAttr>(parameter).getValue())
							.getName());
		}

		ClassToUsedEntities[classDecl];
		for (auto name : names)
		{
			if (auto iter = nameToClassDeclaration.find(name);
					iter != nameToClassDeclaration.end())
			{
				ClassToUsedEntities[classDecl].push_back(iter->second);
			}
		}
	}

	// Round<Draft> can only be used after act draft_round -> DraftRound =
	// round<Draft>, which makes it DraftRound
	ActionInstancesFinder instances(op);
	auto addInstances = [&](mlir::Operation* entity, mlir::Type written) {
		llvm::append_range(ClassToUsedEntities[entity], instances.usedBy(written));
	};
	for (auto instance : op.getOps<mlir::rlc::ActionInstance>())
	{
		llvm::SmallVector<mlir::StringRef, 2> names(
				{ instances.frameOf(instance) });
		for (auto argument : instance.getShugarizedTypes())
		{
			collectClassUsedTyepNames(argument.getType(), names);
			addInstances(instance, argument.getType());
		}
		for (auto name : names)
			if (auto iter = nameToClassDeclaration.find(name);
					iter != nameToClassDeclaration.end())
				ClassToUsedEntities[instance].push_back(iter->second);
	}
	for (auto classDecl : op.getOps<mlir::rlc::ClassDeclaration>())
		for (auto field : classDecl.getMemberFields())
			addInstances(classDecl, field.getDeshugarizedType());

	for (auto alias : op.getOps<mlir::rlc::TypeAliasOp>())
	{
		llvm::SmallVector<mlir::StringRef, 2> names;
		collectClassUsedTyepNames(alias.getAliased(), names);

		ClassToUsedEntities[alias];
		for (auto name : names)
		{
			if (auto iter = nameToClassDeclaration.find(name);
					iter != nameToClassDeclaration.end())
			{
				ClassToUsedEntities[alias].push_back(iter->second);
			}
		}
		addInstances(alias, alias.getAliased());
	}

	while (not ClassToUsedEntities.empty())
	{
		llvm::SmallVector<mlir::Operation*> justEmitted;

		for (auto& entry : ClassToUsedEntities)
		{
			llvm::erase_if(entry.second, [&](mlir::Operation* decl) {
				return not ClassToUsedEntities.contains(decl);
			});
			if (entry.second.empty())
			{
				justEmitted.push_back(entry.first);
				auto e = entry.first;
				out.push_back(entry.first);
			}
		}

		for (auto& entry : justEmitted)
			ClassToUsedEntities.erase(entry);

		if (justEmitted.empty() and not ClassToUsedEntities.empty())
		{
			return mlir::rlc::logError(
					*ClassToUsedEntities.begin()->second.begin(),
					"Forbidden mutual dependency in entities");
		}
	}

	return mlir::success();
}

static mlir::LogicalResult declareEntities(mlir::ModuleOp op)
{
	mlir::IRRewriter rewriter(op.getContext());
	llvm::SmallVector<mlir::Operation*, 2> decls;
	if (getClassDeclarationSortedByDependencies(op, decls).failed())
		return mlir::failure();

	for (auto& decl : decls)
	{
		auto casted = mlir::dyn_cast<mlir::rlc::ClassDeclaration>(decl);
		if (not casted)
			continue;

		llvm::SmallVector<mlir::Type, 2> templates;
		for (auto type :
				 casted.getTemplateParameters().getAsValueRange<mlir::TypeAttr>())
			templates.push_back(type);
		rewriter.setInsertionPoint(casted);
		casted.getResult().setType(
				mlir::rlc::ClassType::getIdentified(
						casted.getContext(), casted.getName(), templates));
	}
	return mlir::success();
}

static mlir::LogicalResult declareActionEntities(mlir::ModuleOp op)
{
	mlir::IRRewriter rewriter(op.getContext());
	llvm::StringMap<mlir::Operation*> decls;
	if (findClassDecls(op, decls).failed())
		return mlir::failure();

	rewriter.setInsertionPointToEnd(op.getBody());
	for (auto action : op.getOps<mlir::rlc::ActionFunction>())
	{
		if (action.getUnmangledName().empty())
		{
			return mlir::rlc::logError(
					action, "Action statements must have a return type");
		}
		mlir::rlc::ClassType type = action.getClassType();

		auto classDecl = rewriter.create<mlir::rlc::ClassDeclaration>(
				action.getLoc(),
				type,
				type.getName(),
				mlir::ArrayRef<mlir::Type>({}),
				nullptr);

		mlir::rlc::markSynthetic(classDecl);

		if (decls.count(type.getName()) != 0)
		{
			auto _ = mlir::rlc::logError(
					action,
					"User defined type clashes with implicit action type " +
							type.getName());
			return mlir::rlc::logRemark(decls[type.getName()], "Type declared here");
		}

		if (llvm::is_contained({ "Int", "Float", "Byte", "Bool" }, type.getName()))
		{
			return mlir::rlc::logError(
					action, "Action type cannot be primitive type " + type.getName());
		}

		decls.try_emplace(type.getName(), classDecl);
	}

	return mlir::success();
}

static mlir::LogicalResult deduceClassBody(
		mlir::ModuleOp op,
		mlir::rlc::ClassDeclaration decl,
		// how many parameters each trait has, with the type that implements it
		const llvm::StringMap<size_t>& traits)
{
	mlir::rlc::ModuleBuilder builder(op);
	mlir::IRRewriter& rewriter = builder.getRewriter();
	rewriter.setInsertionPoint(decl);

	// entities of actions are discovered later, because they require to
	// typecheck the body of the action itself.
	if (builder.isClassOfAction(decl.getType()))
		return mlir::success();

	llvm::SmallVector<mlir::rlc::ClassFieldAttr> newFields;

	llvm::SmallVector<mlir::Type, 2> checkedTemplateParameters;
	mlir::rlc::RLCDialect::ClassRequirements requirements;

	auto scopedConverter = mlir::rlc::RLCTypeConverter(&builder.getConverter());
	scopedConverter.setErrorLocation(decl.getLoc());
	for (auto parameter : decl.getTemplateParameters())
	{
		auto unchecked = mlir::cast<mlir::rlc::UncheckedTemplateParameterType>(
				mlir::cast<mlir::TypeAttr>(parameter).getValue());

		// Traits are not known yet, since their functions mention classes. Only
		// the name is kept, for when what the class asks can be checked.
		mlir::StringAttr trait;
		auto declared = traits.find(unchecked.getTrait().getValue());
		bool hasArguments = declared != traits.end() and
												(declared->second != 1 or unchecked.getValueType());
		if (hasArguments and not decl->hasAttr(mlir::rlc::actionTemplateFrameAttr))
			return mlir::rlc::logError(
					decl,
					"the trait " + declared->first().str() + " of " +
							unchecked.getName().str() +
							" has parameters, only traits without parameters can be used in "
							"a class");
		// The copies of a template action function are the only types its frame
		// can be, and their arguments are checked against such a trait.
		if (hasArguments)
			unchecked = mlir::rlc::UncheckedTemplateParameterType::get(
					op.getContext(), unchecked.getName(), rewriter.getStringAttr(""));
		else if (
				not unchecked.getValueType() and
				(declared != traits.end() or
				 not mlir::rlc::exactlyClass(unchecked.getTrait()).empty()))
		{
			trait = unchecked.getTrait();
			if (auto cls = mlir::rlc::exactlyClass(trait);
					not cls.empty() and
					mlir::rlc::checkExactlyClass(op, cls, decl.getLoc()).failed())
				return mlir::failure();
			unchecked = mlir::rlc::UncheckedTemplateParameterType::get(
					op.getContext(),
					unchecked.getName(),
					rewriter.getStringAttr(""),
					unchecked.getIsPack());
		}

		auto checkedParameterType = scopedConverter.convertType(unchecked);
		if (trait)
			requirements.required.push_back({ checkedParameterType, trait });
		if (not checkedParameterType)
		{
			return mlir::rlc::logError(
					decl,
					"While analyzing class declaration, could not understand the "
					"semantics of " +
							mlir::rlc::prettyType(unchecked));
		}
		checkedTemplateParameters.push_back(checkedParameterType);
		auto actualType =
				mlir::cast<mlir::rlc::TemplateParameterType>(checkedParameterType);
		if (decl->hasAttr(mlir::rlc::actionTemplateFrameAttr) and
				(actualType.isValueParameter() or actualType.getIsPack()))
			return mlir::rlc::logError(
					decl,
					"template parameters of action functions can only be types, " +
							actualType.getName() + " is not");
		scopedConverter.registerType(actualType.getName(), actualType);
	}

	for (auto field : decl.getOps<mlir::rlc::ClassFieldDeclaration>())
	{
		auto converted = scopedConverter.convertType(
				field.getDeclaration().getDeshugarizedType());
		if (!converted)
		{
			return mlir::failure();
		}
		if (auto expansion =
						mlir::dyn_cast<mlir::rlc::PackExpansionType>(converted))
		{
			converted = expansion.getPattern();
			if (!mlir::rlc::isPackParameter(converted))
				return mlir::rlc::logError(
						field, "expected a type pack for field expansion");
		}
		else if (mlir::rlc::hasUnexpandedPack(converted))
			return mlir::rlc::logError(field, "a type pack field must end with ...");
		newFields.push_back(
				mlir::rlc::ClassFieldAttr::get(
						field.getDeclaration().getName(), converted));

		if (field.getDeclaration().getShugarizedType())
		{
			auto shugarizedType = scopedConverter.shugarizedConvertType(
					field.getDeclaration().getShugarizedType().getType());
			if (!shugarizedType)
			{
				return mlir::failure();
			}
			field.setDeclarationAttr(
					mlir::rlc::ClassFieldDeclarationAttr::get(
							field.getContext(),
							newFields.back(),
							field.getDeclaration().getShugarizedType().replaceType(
									shugarizedType)));
		}
		else
			field.setDeclarationAttr(
					mlir::rlc::ClassFieldDeclarationAttr::get(
							field.getContext(), newFields.back(), nullptr));
	}
	for (auto pack : newFields)
	{
		if (!mlir::rlc::isPackParameter(pack.getType()))
			continue;
		auto prefix = (pack.getName() + "_").str();
		for (auto field : newFields)
		{
			auto suffix = field.getName();
			unsigned index;
			if (suffix.consume_front(prefix) && !suffix.getAsInteger(10, index))
				return mlir::rlc::logError(
						decl,
						"field " + field.getName() + " conflicts with pack expansion");
		}
	}
	auto finalType = mlir::rlc::ClassType::getIdentified(
			decl.getContext(), decl.getName(), checkedTemplateParameters);

	// the frame of a template action has members once it is type checked
	if (not decl->hasAttr(mlir::rlc::actionTemplateFrameAttr) and
			finalType.setBody(newFields).failed())
	{
		assert(false && "unrechable");
		return mlir::failure();
	}

	decl.getResult().setType(finalType);
	decl.setTemplateParametersAttr(
			rewriter.getTypeArrayAttr(checkedTemplateParameters));

	// what the fields ask of the parameters of this class is asked by it too
	auto& pending = scopedConverter.getPendingRequirements();
	for (auto [location, type] : pending)
		if (not mlir::rlc::canCheckRequirements(type))
			requirements.required.push_back({ type, nullptr });
	mlir::rlc::emitRequirements(rewriter, pending, /*onlyConcrete=*/true);
	if (not requirements.required.empty())
	{
		requirements.parameters = checkedTemplateParameters;
		op.getContext()
				->getLoadedDialect<mlir::rlc::RLCDialect>()
				->classRequirements[decl.getName()] = std::move(requirements);
	}

	return mlir::success();
}

// Marks deferred as waiting for the types generated by actions, and records
// which names are missing.
static void deferUntilActionsAreChecked(
		mlir::Operation* deferred, llvm::ArrayRef<std::string> unknownNames)
{
	llvm::SmallVector<llvm::StringRef, 2> uniqueNames;
	for (auto& name : unknownNames)
		if (not llvm::is_contained(uniqueNames, name))
			uniqueNames.push_back(name);
	deferred->setAttr(
			mlir::rlc::deferredTypeNamesAttr,
			mlir::Builder(deferred->getContext()).getStrArrayAttr(uniqueNames));
}

// Resolves alias, or leaves it marked as deferred when it refers to a type
// name that is not declared yet, which may be a type generated by an action.
static mlir::LogicalResult resolveOrDeferAlias(
		mlir::ModuleOp op, mlir::rlc::TypeAliasOp alias)
{
	mlir::rlc::ModuleBuilder builder(op);
	llvm::SmallVector<std::string, 2> unknownNames;
	builder.getConverter().setErrorLocation(alias.getLoc());
	builder.getConverter().setUnknownNamesSink(&unknownNames);
	auto converted = builder.getConverter().convertType(alias.getAliased());
	builder.getConverter().setUnknownNamesSink(nullptr);
	if (not converted)
	{
		if (unknownNames.empty())
			return mlir::rlc::logError(
					alias, "right hand of using is not a valid type");
		deferUntilActionsAreChecked(alias, unknownNames);
		return mlir::success();
	}
	alias->removeAttr(mlir::rlc::deferredTypeNamesAttr);
	mlir::OpBuilder assumptions(alias);
	if (alias.typeCheck(builder).failed())
		return mlir::failure();
	mlir::rlc::emitRequirements(
			assumptions,
			builder.getConverter().getPendingRequirements(),
			/*onlyConcrete=*/true);
	return mlir::success();
}

static mlir::LogicalResult deduceEntitiesBodies(mlir::ModuleOp op)
{
	llvm::SmallVector<mlir::Operation*, 2> decls;
	if (getClassDeclarationSortedByDependencies(op, decls).failed())
		return mlir::failure();

	llvm::StringMap<size_t> traits;
	for (auto trait : op.getOps<mlir::rlc::UncheckedTraitDefinition>())
		traits[trait.getName()] = trait.getTemplateParameters().size();
	for (auto trait : op.getOps<mlir::rlc::TraitDefinition>())
		traits[trait.getMetaType().getName()] =
				trait.getMetaType().getTemplateParameters().size();

	for (auto& decl : decls)
	{
		if (auto casted = mlir::dyn_cast<mlir::rlc::ClassDeclaration>(decl))
		{
			if (deduceClassBody(op, casted, traits).failed())
				return mlir::failure();
		}
		else if (auto casted = mlir::dyn_cast<mlir::rlc::TypeAliasOp>(decl))
		{
			if (resolveOrDeferAlias(op, casted).failed())
				return mlir::failure();
		}
		else if (auto casted = mlir::dyn_cast<mlir::rlc::ActionInstance>(decl))
		{
			if (mlir::rlc::deduceActionInstance(op, casted).failed())
				return mlir::failure();
		}
	}

	return mlir::success();
}

// Resolves the aliases that name types generated by actions, directly or
// through other aliases. Each round resolves those whose names are all
// known by then, until a round resolves none.
static mlir::LogicalResult resolveRemainingAliases(mlir::ModuleOp op)
{
	llvm::SmallVector<mlir::rlc::TypeAliasOp> pending;
	for (auto alias : op.getOps<mlir::rlc::TypeAliasOp>())
		if (alias->hasAttr(mlir::rlc::deferredTypeNamesAttr))
			pending.push_back(alias);

	while (not pending.empty())
	{
		auto count = pending.size();
		for (auto alias : pending)
			if (resolveOrDeferAlias(op, alias).failed())
				return mlir::failure();
		llvm::erase_if(pending, [](mlir::rlc::TypeAliasOp alias) {
			return not alias->hasAttr(mlir::rlc::deferredTypeNamesAttr);
		});
		if (pending.size() != count)
			continue;

		// Report the aliases whose missing names are not other aliases, since
		// the others are only missing because of them. Aliases do not depend
		// on each other in a cycle, which was checked when sorting them.
		llvm::StringSet<> pendingNames;
		for (auto alias : pending)
			pendingNames.insert(alias.getName());
		for (auto alias : pending)
		{
			auto names = alias->getAttrOfType<mlir::ArrayAttr>(
					mlir::rlc::deferredTypeNamesAttr);
			if (llvm::any_of(
							names.getAsValueRange<mlir::StringAttr>(),
							[&](llvm::StringRef name) {
								return pendingNames.contains(name);
							}))
				continue;
			mlir::rlc::ModuleBuilder builder(op);
			auto _ = alias.typeCheck(builder);
		}
		return mlir::failure();
	}
	return mlir::success();
}

// Resolves the signatures of the functions that are not resolved yet. The
// converter is created here so that it sees the types declared so far.
//
// Signatures are resolved twice. The first time is before actions are type
// checked, and a signature that refers to a type name not declared yet is
// left unresolved, since it may be a type generated by an action. The
// second time is after actions are type checked, and every failure is
// reported.
static mlir::LogicalResult resolveSignatures(
		mlir::ModuleOp op, bool deferUnknownTypeNames)
{
	mlir::rlc::RLCTypeConverter converter(op);
	mlir::IRRewriter rewriter(op.getContext());

	llvm::SmallVector<mlir::rlc::FunctionOp, 4> funs;
	for (auto fun : op.getOps<mlir::rlc::FunctionOp>())
		if (not fun.hasResolvedSignature())
			funs.push_back(fun);

	for (auto fun : funs)
	{
		llvm::SmallVector<std::string, 2> unknownNames;
		if (deferUnknownTypeNames)
			converter.setUnknownNamesSink(&unknownNames);
		if (fun.typeCheckFunctionDeclaration(rewriter, converter).succeeded())
		{
			fun->removeAttr(mlir::rlc::deferredTypeNamesAttr);
			// those of a template are checked in each of its instances
			mlir::OpBuilder assumptions(fun);
			if (not fun.isDeclaration())
				assumptions.setInsertionPointToStart(&fun.getBody().front());
			mlir::rlc::emitRequirements(
					assumptions, converter.getPendingRequirements(), fun.isDeclaration());
			continue;
		}
		if (unknownNames.empty())
			return mlir::failure();

		deferUntilActionsAreChecked(fun, unknownNames);
	}

	return mlir::success();
}

static mlir::LogicalResult resolveSignaturesBeforeActions(mlir::ModuleOp op)
{
	return resolveSignatures(op, true);
}

static mlir::LogicalResult resolveRemainingSignatures(mlir::ModuleOp op)
{
	return resolveSignatures(op, false);
}

static bool isControlFlowTerminated(mlir::Operation* current);

static bool isInnerControlFlowTerminated(mlir::Operation* current)
{
	auto dynCasted = mlir::dyn_cast<mlir::RegionBranchOpInterface>(current);

	if (!dynCasted)
		return false;

	llvm::SmallVector<mlir::RegionSuccessor, 4> next;
	mlir::DenseSet<mlir::Region*> visited;

	dynCasted.getEntrySuccessorRegions({}, next);

	// bfs to see if every path is return termintead
	while (!next.empty())
	{
		llvm::SmallVector<mlir::RegionSuccessor, 4> newNexts;
		for (auto node : next)
		{
			// if we jump to the parent, then we found a path that
			// is not return terminated
			if (node.isOperation())
				return false;

			visited.insert(node.getSuccessor());

			// if the target region is return terminated on every path, do not
			// continue analyzing this path
			if (isControlFlowTerminated(&node.getSuccessor()->front().front()))
				continue;

			dynCasted.getSuccessorRegions(*node.getSuccessor(), newNexts);
		}

		// erase the paths we already considered
		llvm::erase_if(newNexts, [&](mlir::RegionSuccessor succ) {
			return visited.contains(succ.getSuccessor());
		});

		next = std::move(newNexts);
	}

	return true;
}

static bool isControlFlowTerminated(mlir::Operation* current)
{
	while (current != nullptr)
	{
		if (llvm::isa<mlir::rlc::ReturnStatement, mlir::rlc::ReturnTypeStatement>(
						current) or
				isInnerControlFlowTerminated(current))
			return true;

		current = current->getNextNode();
	}

	return false;
}

// checks that every path is terminated with a return statement
static mlir::LogicalResult checkReturnsPath(mlir::rlc::FunctionOp fun)
{
	if (not isControlFlowTerminated(&fun.getBody().front().front()))
		return mlir::rlc::logError(
				fun,
				"Non void function requires to be terminated by a return "
				"statement");

	return mlir::success();
}

// enum field expressions are already moved to their proper location
// when we type check, but we type check them again here
// so that we can reserialize properly the file if we need to
static mlir::LogicalResult deduceEnumFieldTypes(mlir::ModuleOp op)
{
	mlir::rlc::ModuleBuilder builder(op);

	mlir::IRRewriter rewriter(op.getContext());
	llvm::SmallVector<mlir::rlc::EnumDeclarationOp, 4> funs(
			op.getOps<mlir::rlc::EnumDeclarationOp>());

	for (auto enumDecl : funs)
	{
		for (auto field : enumDecl.getOps<mlir::rlc::EnumFieldDeclarationOp>())
		{
			for (auto exp : field.getOps<mlir::rlc::EnumFieldExpressionOp>())
			{
				llvm::SmallVector<mlir::Operation*, 4> ops;
				for (auto& op : exp.getBody().front())
					ops.push_back(&op);
				for (auto& op : ops)
				{
					if (mlir::rlc::typeCheck(*op, builder).failed())
						return mlir::failure();
				}
			}
		}
	}
	return mlir::success();
}

static mlir::LogicalResult typeCheckFunctionBody(
		mlir::rlc::ModuleBuilder& builder, mlir::rlc::FunctionOp fun)
{
	auto _ = builder.addSymbolTable();
	for (auto templateParameter : fun.getTemplateParameters())
	{
		auto casted = mlir::cast<mlir::rlc::TemplateParameterType>(
				mlir::cast<mlir::TypeAttr>(templateParameter).getValue());
		builder.getConverter().registerType(casted.getName(), casted);
		if (casted.isIntParameter())
		{
			builder.getRewriter().setInsertionPoint(&fun.getBody().front().front());
			auto integerLiteral =
					builder.getRewriter().create<mlir::rlc::IntegerLiteralUse>(
							fun->getParentOfType<mlir::ModuleOp>().getLoc(),
							mlir::rlc::IntegerType::getInt64(fun.getContext()),
							casted);
			mlir::rlc::markSynthetic(integerLiteral);
			builder.getSymbolTable().add(casted.getName(), integerLiteral);
		}
		else if (casted.isValueParameter())
		{
			// Function references are reflected at compile time, never materialized.
			if (mlir::isa<mlir::FunctionType>(casted.getValueType()))
				continue;
			builder.getRewriter().setInsertionPoint(&fun.getBody().front().front());
			auto value = builder.getRewriter().create<mlir::rlc::ValueLiteralUse>(
					fun->getParentOfType<mlir::ModuleOp>().getLoc(),
					casted.getValueType(),
					casted);
			mlir::rlc::markSynthetic(value);
			builder.getSymbolTable().add(casted.getName(), value);
		}
		else
		{
			if (auto trait = casted.getTrait())
				builder.addTraitToAviableOverloads(trait);
		}
	}

	if (mlir::rlc::typeCheck(*fun.getOperation(), builder).failed())
		return mlir::failure();

	bool needsRet =
			not fun.getResultTypes().empty() and
			not mlir::isa<mlir::rlc::VoidType>(fun.getResultTypes()[0]) and
			not fun.isDeclaration();

	if (needsRet)
	{
		if (checkReturnsPath(fun).failed())
			return mlir::failure();
	}
	return mlir::success();
}

// Wrappers and compiled programs call the precondition of f as can_f, so a
// program cannot declare that function too.
mlir::LogicalResult mlir::rlc::checkPreconditionNames(mlir::ModuleOp op)
{
	llvm::StringMap<mlir::rlc::FunctionOp> declared;
	for (auto fun : op.getOps<mlir::rlc::FunctionOp>())
		if (fun.getUnmangledName().starts_with("can_"))
			declared[fun.getMangledName()] = fun;
	if (declared.empty())
		return mlir::success();

	const auto check = [&](mlir::Operation* fun,
												 llvm::StringRef name,
												 bool isMember,
												 mlir::TypeRange inputs) -> mlir::LogicalResult {
		auto canName = ("can_" + name).str();
		auto type = mlir::FunctionType::get(
				op.getContext(),
				inputs,
				{ mlir::rlc::BoolType::get(op.getContext()) });
		auto found = declared.find(mlir::rlc::mangledName(canName, isMember, type));
		if (found == declared.end())
			return mlir::success();
		auto _ = mlir::rlc::logError(
				found->second,
				"Function " + canName +
						" has the name and the arguments of the precondition of " + name +
						", give it another name");
		return mlir::rlc::logRemark(fun, name + " is defined here.");
	};

	for (auto fun : op.getOps<mlir::rlc::FunctionOp>())
		if (not fun.getPrecondition().empty() and
				check(
						fun,
						fun.getUnmangledName(),
						fun.getIsMemberFunction(),
						fun.getFunctionType().getInputs())
						.failed())
			return mlir::failure();

	for (auto action : op.getOps<mlir::rlc::ActionFunction>())
		if (check(
						action,
						action.getUnmangledName(),
						action.getIsMemberFunction(),
						action.getFunctionType().getInputs())
						.failed())
			return mlir::failure();
	return mlir::success();
}

static mlir::LogicalResult deduceOperationTypes(mlir::ModuleOp op)
{
	if (mlir::rlc::checkPreconditionNames(op).failed())
		return mlir::failure();

	mlir::rlc::ModuleBuilder builder(op);

	mlir::IRRewriter rewriter(op.getContext());

	mlir::rlc::FunctionTypeChecker checker(builder);
	// checking bodies declares no functions
	mlir::rlc::FunctionNamesScope names(op);
	llvm::SmallVector<mlir::rlc::FunctionOp, 4> funs(
			op.getOps<mlir::rlc::FunctionOp>());
	for (auto fun : funs)
	{
		if (fun.isDeclaration())
			continue;

		for (auto overload : builder.getSymbolTable().get(fun.getUnmangledName()))
		{
			if (overload.getType() == fun.getType() and overload != fun)
			{
				auto _ = mlir::rlc::logError(
						fun, "Multiple definitions of function " + fun.getUnmangledName());
				auto _2 = mlir::rlc::logRemark(
						overload.getDefiningOp(), "Previous definition here.");

				return mlir::failure();
			}
		}

		if (checker.check(fun).failed())
			return mlir::failure();
	}
	return mlir::success();
}

// Checks what the classes written so far ask of their arguments, now that
// every function is known. What is in the branches of functions waits until
// those never taken are removed.
static mlir::LogicalResult checkTypeRequirements(mlir::ModuleOp op)
{
	mlir::rlc::ModuleBuilder builder(op);
	return mlir::rlc::checkAndEraseRequirements(
			op, op, builder.getSymbolTable(), /*skipBranches=*/true);
}

static mlir::LogicalResult deduceTraitTypes(mlir::ModuleOp op)
{
	mlir::rlc::ModuleBuilder builder(op);
	mlir::IRRewriter rewriter(op.getContext());

	llvm::SmallVector<mlir::rlc::UncheckedTraitDefinition, 4> funs(
			op.getOps<mlir::rlc::UncheckedTraitDefinition>());
	llvm::StringMap<mlir::rlc::UncheckedTraitDefinition> alreadyDeclared;

	for (auto fun : funs)
	{
		if (alreadyDeclared.contains(fun.getName()))
		{
			auto _ = mlir::rlc::logError(
					fun, "Trait " + fun.getName() + " already declared");

			return mlir::rlc::logRemark(
					alreadyDeclared[fun.getName()], "Previous declaration here");
		}
		alreadyDeclared[fun.getName()] = fun;
	}
	for (auto fun : funs)
	{
		if (mlir::rlc::typeCheck(*fun.getOperation(), builder).failed())
			return mlir::failure();
	}
	return mlir::success();
}

static mlir::LogicalResult deduceActionsMainFunctionType(mlir::ModuleOp op)
{
	mlir::IRRewriter rewriter(op.getContext());

	mlir::rlc::ModuleBuilder builder(op);
	llvm::SmallVector<mlir::rlc::ActionFunction, 4> funs(
			op.getOps<mlir::rlc::ActionFunction>());
	for (auto action : op.getOps<mlir::rlc::ActionTemplate>())
		funs.push_back(action.getFunction());

	for (auto fun : funs)
	{
		auto scope = builder.addSymbolTable();
		auto action = mlir::rlc::getActionTemplate(fun);
		if (action)
		{
			if (mlir::rlc::deduceActionTemplateParameters(action, builder).failed())
				return mlir::failure();
			builder.registerAction(fun);
		}
		mlir::rlc::bindActionTemplateParameters(fun, builder);

		builder.getConverter().setErrorLocation(fun.getLoc());
		auto funType = builder.typeOfAction(fun);
		if (funType == nullptr)
		{
			return mlir::rlc::logError(
					fun,
					mlir::rlc::prettyType(fun.getClassType()) +
							" is not allowed as action return type");
		}

		llvm::SmallVector<mlir::Type, 4> convertedArgs;
		for (auto arg : fun.getFunctionType().getInputs())
		{
			auto converted = builder.getConverter().convertType(arg);
			if (not converted)
			{
				return mlir::rlc::logError(
						fun,
						"No known type named " + mlir::rlc::prettyType(arg) +
								" in argument of Action Function declaration");
			}
			convertedArgs.emplace_back(converted);
		}

		auto convertedReturnType = builder.getConverter().convertType(funType);
		// converted only when the type is valid, not to report its errors twice
		auto shugarized =
				convertedReturnType ? builder.getConverter().shugarizedConvertType(fun.getFunctionType()) : mlir::Type();
		if (convertedReturnType == nullptr or shugarized == nullptr)
		{
			return mlir::rlc::logError(
					fun,
					"Return type of Action Function declaration must be a name, got "
					"instead " +
							mlir::rlc::prettyType(funType));
		}

		auto actionType = mlir::FunctionType::get(
				op.getContext(), convertedArgs, { convertedReturnType });
		auto isDoneType = mlir::FunctionType::get(
				rewriter.getContext(),
				mlir::TypeRange({ funType }),
				mlir::TypeRange({ mlir::rlc::BoolType::get(rewriter.getContext()) }));

		rewriter.setInsertionPoint(fun);
		fun.getResult().setType(actionType);
		fun.setInfoAttr(
				fun.getInfo().replaceTypes(mlir::cast<mlir::FunctionType>(shugarized)));
		fun.getIsDoneFunction().setType(isDoneType);
		if (action)
			mlir::rlc::declareActionTemplateFunction(action);
	}
	return mlir::success();
}

// const NAME = function(): returns the function or action named `function`
// that takes no arguments and is neither a member function nor a template,
// or nullptr if there is none.
static mlir::Value findGlobalInitializer(
		mlir::rlc::ModuleBuilder& builder, mlir::rlc::ConstantGlobalOp global)
{
	auto callee =
			mlir::cast<mlir::FlatSymbolRefAttr>(global.getValues()).getValue();
	mlir::Value found = nullptr;
	for (auto candidate : builder.getSymbolTable().get(callee))
	{
		auto* definition = candidate.getDefiningOp();
		if (not mlir::isa_and_nonnull<
						mlir::rlc::FunctionOp,
						mlir::rlc::ActionFunction>(definition))
			continue;
		if (auto fun = mlir::dyn_cast<mlir::rlc::FunctionOp>(definition);
				fun and (fun.getIsMemberFunction() or fun.isTemplate().succeeded()))
			continue;
		auto type = mlir::dyn_cast<mlir::FunctionType>(candidate.getType());
		if (not type or type.getNumInputs() != 0)
			continue;
		found = candidate;
	}
	return found;
}

// const NAME = function(): the global takes the type returned by the function.
// Globals whose type is already known are skipped. Like signatures, global
// types are deduced before and after actions are type checked. The first
// time, globals initialized by a function whose signature is not resolved
// yet are skipped.
static mlir::LogicalResult deduceGlobalTypes(
		mlir::ModuleOp op, bool skipUnresolvedInitializers)
{
	mlir::rlc::ModuleBuilder builder(op);
	llvm::StringSet<> unresolvedFunctions;
	for (auto fun : op.getOps<mlir::rlc::FunctionOp>())
		if (not fun.hasResolvedSignature())
			unresolvedFunctions.insert(fun.getUnmangledName());

	for (auto global : op.getOps<mlir::rlc::ConstantGlobalOp>())
	{
		if (not global.isInitializedByCall() or global.hasResolvedType())
			continue;

		auto callee =
				mlir::cast<mlir::FlatSymbolRefAttr>(global.getValues()).getValue();
		auto initializer = findGlobalInitializer(builder, global);
		if (not initializer and skipUnresolvedInitializers and
				unresolvedFunctions.contains(callee))
			continue;
		if (not initializer)
			return mlir::rlc::logError(
					global,
					"No function named " + callee.str() +
							" without arguments to initialize " + global.getName().str());

		auto type = mlir::cast<mlir::FunctionType>(initializer.getType());
		if (type.getNumResults() != 1 or
				mlir::isa<mlir::rlc::VoidType>(type.getResult(0)))
			return mlir::rlc::logError(
					global,
					"Function " + callee.str() + " used to initialize " +
							global.getName().str() + " does not return a value");

		global.getResult().setType(type.getResult(0));
	}
	return mlir::success();
}

static mlir::LogicalResult deduceGlobalTypesBeforeActions(mlir::ModuleOp op)
{
	return deduceGlobalTypes(op, true);
}

static mlir::LogicalResult deduceRemainingGlobalTypes(mlir::ModuleOp op)
{
	return deduceGlobalTypes(op, false);
}

// Collects the globals initialized by a call that are read, directly or
// through calls, by the given function.
static void collectReadGlobals(
		mlir::Operation* function,
		llvm::SmallPtrSetImpl<mlir::Operation*>& visited,
		llvm::SetVector<mlir::rlc::ConstantGlobalOp>& out)
{
	if (not visited.insert(function).second)
		return;
	function->walk([&](mlir::Operation* op) {
		for (auto operand : op->getOperands())
		{
			auto* definition = operand.getDefiningOp();
			if (not definition or definition == function)
				continue;
			if (auto global = mlir::dyn_cast<mlir::rlc::ConstantGlobalOp>(definition))
			{
				if (global.isInitializedByCall())
					out.insert(global);
			}
			else if (mlir::isa<mlir::rlc::FunctionOp, mlir::rlc::ActionFunction>(
									 definition))
			{
				collectReadGlobals(definition, visited, out);
			}
		}
	});
}

// Globals initialized by a call run their initializers before main, each
// after the globals it reads. const A = f() is invalid if f reads A, directly
// or through other globals.
mlir::FailureOr<llvm::SmallVector<mlir::rlc::ConstantGlobalOp, 4>>
mlir::rlc::orderGlobalInitializers(mlir::ModuleOp op)
{
	mlir::rlc::ModuleBuilder builder(op);
	llvm::DenseMap<mlir::Operation*, llvm::SetVector<mlir::rlc::ConstantGlobalOp>>
			reads;
	llvm::SmallVector<mlir::rlc::ConstantGlobalOp, 4> globals;
	for (auto global : op.getOps<mlir::rlc::ConstantGlobalOp>())
	{
		if (not global.isInitializedByCall())
			continue;
		globals.push_back(global);
		llvm::SmallPtrSet<mlir::Operation*, 8> visited;
		if (auto initializer = findGlobalInitializer(builder, global))
			collectReadGlobals(initializer.getDefiningOp(), visited, reads[global]);
	}

	llvm::SmallVector<mlir::rlc::ConstantGlobalOp, 4> ordered;
	llvm::DenseMap<mlir::Operation*, int> state;	// 1 = in progress, 2 = done
	std::function<mlir::LogicalResult(mlir::rlc::ConstantGlobalOp)> visit =
			[&](mlir::rlc::ConstantGlobalOp global) -> mlir::LogicalResult {
		auto& current = state[global];
		if (current == 2)
			return mlir::success();
		if (current == 1)
			return mlir::rlc::logError(
					global,
					"The initialization of global " + global.getName().str() +
							" depends on its own value");
		current = 1;
		for (auto read : reads[global])
			if (visit(read).failed())
				return mlir::failure();
		state[global] = 2;
		ordered.push_back(global);
		return mlir::success();
	};
	for (auto global : globals)
		if (visit(global).failed())
			return mlir::failure();
	return ordered;
}

static mlir::LogicalResult checkGlobalInitializationCycles(mlir::ModuleOp op)
{
	return mlir::success(mlir::succeeded(mlir::rlc::orderGlobalInitializers(op)));
}

static mlir::LogicalResult areArgumentsEqual(
		mlir::FunctionType lhs, mlir::FunctionType rhs)
{
	if (lhs.getNumInputs() != rhs.getNumInputs())
		return mlir::failure();

	for (auto [l, r] : llvm::zip(lhs.getInputs(), rhs.getInputs()))
		if (l != r)
			return mlir::failure();

	return mlir::success();
}

static mlir::LogicalResult checkForActionRedefinitions(
		mlir::rlc::ActionFunction typeChecked,
		llvm::StringMap<mlir::FunctionType>& actionNameToMainFunctionType)
{
	auto candidate =
			actionNameToMainFunctionType.find(typeChecked.getUnmangledName());
	if (candidate == actionNameToMainFunctionType.end())
	{
		actionNameToMainFunctionType[typeChecked.getUnmangledName()] =
				typeChecked.getFunctionType();
		return mlir::success();
	}
	if (areArgumentsEqual(candidate->getValue(), typeChecked.getFunctionType())
					.succeeded())
	{
		return logError(
				typeChecked,
				"Redefinition of action function named " +
						typeChecked.getUnmangledName());
	}
	actionNameToMainFunctionType[typeChecked.getUnmangledName()] =
			typeChecked.getFunctionType();
	return mlir::success();
}

static mlir::LogicalResult typeCheckActions(mlir::ModuleOp op)
{
	mlir::IRRewriter rewriter(op.getContext());
	llvm::StringMap<mlir::FunctionType> actionNameToMainFunctionType;

	bool foundOne = true;
	// the actions are allowed to type check each other, but that means that they
	// will change in the process, so if one typechecks and change, we have to
	// start again typechecking them all. if one typechecks and does not change,
	// it can't possible have changed any other either.
	while (foundOne)
	{
		foundOne = false;
		llvm::SmallVector<mlir::rlc::ActionFunction, 4> funs(
				op.getOps<mlir::rlc::ActionFunction>());
		for (auto fun : funs)
		{
			auto typeChecked = mlir::rlc::detail::typeCheckAction(fun);
			if (typeChecked == nullptr)
				return mlir::failure();
			if (typeChecked == fun)
				continue;

			foundOne = true;
			if (checkForActionRedefinitions(typeChecked, actionNameToMainFunctionType)
							.failed())
				return mlir::failure();
			break;
		}
	}
	return mlir::success();
}

// Type patterns constrain the values of type arguments. Keep them separate
// from the signature used to type check calls before their values are known.
// With deferUnknownTypeNames, a pattern that refers to a type name not
// declared yet leaves fun marked as deferred.
static mlir::LogicalResult resolveTypePatterns(
		mlir::rlc::ModuleBuilder& builder,
		mlir::rlc::CompileTimeFunctionOp fun,
		bool deferUnknownTypeNames)
{
	using namespace mlir::rlc;
	auto signature = fun.getFunctionType();
	if (!llvm::any_of(signature.getInputs(), [](mlir::Type t) {
				return mlir::isa<TypePatternType>(t);
			}))
		return mlir::success();
	fun->removeAttr(deferredTypeNamesAttr);
	if (deferUnknownTypeNames)
	{
		llvm::SmallVector<std::string, 2> unknownNames;
		RLCTypeConverter attempt(&builder.getConverter());
		attempt.setErrorLocation(fun.getLoc());
		attempt.setUnknownNamesSink(&unknownNames);
		if (auto declared =
						fun->getAttrOfType<mlir::ArrayAttr>("pattern_parameters"))
			for (auto raw : declared.getAsValueRange<mlir::TypeAttr>())
				if (auto parameter = mlir::dyn_cast_or_null<TemplateParameterType>(
								attempt.convertType(raw)))
					attempt.registerType(parameter.getName(), parameter);
		for (auto input : signature.getInputs())
			if (auto pattern = mlir::dyn_cast<TypePatternType>(input))
				if (not attempt.convertType(pattern.getPattern()) and
						unknownNames.empty())
					return mlir::failure();
		if (not unknownNames.empty())
		{
			deferUntilActionsAreChecked(fun, unknownNames);
			return mlir::success();
		}
	}
	RLCTypeConverter converter(&builder.getConverter());
	converter.setErrorLocation(fun.getLoc());
	mlir::Builder attrs(fun.getContext());
	llvm::SmallVector<mlir::Type> parameters;
	if (auto declared = fun->getAttrOfType<mlir::ArrayAttr>("pattern_parameters"))
	{
		for (auto raw : declared.getAsValueRange<mlir::TypeAttr>())
		{
			auto checked = converter.convertType(raw);
			if (!checked)
				return mlir::failure();
			auto parameter = mlir::cast<TemplateParameterType>(checked);
			converter.registerType(parameter.getName(), parameter);
			parameters.push_back(parameter);
		}
		rememberWrittenTraits(fun, declared, converter);
		fun->setAttr("pattern_parameters", attrs.getTypeArrayAttr(parameters));
	}
	llvm::SmallVector<mlir::Type> inputs, patterns;
	for (auto input : signature.getInputs())
	{
		if (auto pattern = mlir::dyn_cast<TypePatternType>(input))
		{
			auto resolved = converter.convertType(pattern.getPattern());
			if (!resolved)
				return mlir::failure();
			if (hasUnexpandedPack(resolved))
				return logError(fun, "a type pattern cannot match a bare pack");
			// Keep aliases in map rules when formatting the checked module.
			if (fun->hasAttr("map_row") || fun->hasAttr("map_extra"))
			{
				auto written = converter.shugarizedConvertType(pattern.getPattern());
				if (!written)
					return mlir::failure();
				fun->setAttr("map_input", mlir::TypeAttr::get(written));
			}
			patterns.push_back(resolved);
			input = TypeType::get(fun.getContext());
		}
		else
			patterns.push_back(TypeType::get(fun.getContext()));
		inputs.push_back(input);
	}
	for (auto parameter : parameters)
	{
		bool used = false;
		for (auto pattern : patterns)
			pattern.walk([&](mlir::Type t) { used |= t == parameter; });
		if (!used)
			return logError(
					fun,
					"cannot deduce template parameter " +
							mlir::cast<TemplateParameterType>(parameter).getName());
	}
	fun->setAttr("type_patterns", attrs.getTypeArrayAttr(patterns));
	fun.setFunctionType(
			mlir::FunctionType::get(
					fun.getContext(), inputs, signature.getResults()));
	return mlir::success();
}

// Converts the kinds of the parameters and of the result of fun, as written
// in its signature, to the types the compiler uses for them.
static mlir::LogicalResult resolveCompileTimeSignature(
		mlir::rlc::ModuleBuilder& builder, mlir::rlc::CompileTimeFunctionOp fun)
{
	auto convert = [&](mlir::Type kind) -> mlir::Type {
		if (mlir::isa<mlir::rlc::TypeType>(kind))
			return kind;
		builder.getConverter().setErrorLocation(fun.getLoc());
		auto converted = builder.getConverter().convertType(kind);
		if (converted == nullptr or not mlir::rlc::isCompileTimeKind(converted))
			return nullptr;
		return converted;
	};

	auto fType = fun.getFunctionType();
	llvm::SmallVector<mlir::Type, 2> inputs;
	for (auto kind : fType.getInputs())
	{
		inputs.push_back(convert(kind));
		if (inputs.back() == nullptr)
			return mlir::rlc::logError(
					fun,
					"the parameters of compile time functions must be types, Int, "
					"Bool, Float or StringLiteral");
	}

	// functions that return nothing can still change their arguments
	mlir::Type result = mlir::rlc::VoidType::get(fun.getContext());
	if (fType.getNumResults() == 1 and
			not mlir::isa<mlir::rlc::VoidType>(fType.getResult(0)))
		result = convert(fType.getResult(0));
	if (fType.getNumResults() > 1 or result == nullptr)
		return mlir::rlc::logError(
				fun,
				"compile time functions must return nothing, a type, an Int, a "
				"Bool, a Float or a StringLiteral");

	fun.setFunctionType(
			mlir::FunctionType::get(fun.getContext(), inputs, result));
	return mlir::success();
}

// Returns the name of a function the program declares to initialize, assign
// or destroy cls or one of its fields, which compile time evaluation would not
// run, or an empty string. Signatures are not resolved yet, the first
// parameter is compared by the name of its type.
static llvm::StringRef customLifecycleFunction(
		mlir::ModuleOp module,
		mlir::rlc::ClassType cls,
		llvm::SmallPtrSetImpl<mlir::Type>& visited)
{
	if (not visited.insert(cls).second)
		return "";
	for (auto fun : module.getOps<mlir::rlc::FunctionOp>())
	{
		auto name = fun.getUnmangledName();
		if (name != "init" and name != "assign" and name != "drop")
			continue;
		auto inputs = fun.getFunctionType().getInputs();
		if (inputs.empty())
			continue;
		auto first = inputs.front();
		if (auto use = mlir::dyn_cast<mlir::rlc::ScalarUseType>(first))
			if (use.getUnderlying() == nullptr and use.getReadType() == cls.getName())
				return name;
		if (first == cls)
			return name;
	}
	for (auto member : cls.getMembers())
		if (auto field = mlir::dyn_cast<mlir::rlc::ClassType>(member.getType()))
			if (auto found = customLifecycleFunction(module, field, visited);
					not found.empty())
				return found;
	return "";
}

static mlir::LogicalResult checkNoCustomLifecycle(
		mlir::rlc::CompileTimeFunctionOp fun)
{
	auto module = fun->getParentOfType<mlir::ModuleOp>();
	llvm::SmallPtrSet<mlir::Type, 4> checked;
	auto check = [&](mlir::Operation* op,
									 mlir::Type type) -> mlir::LogicalResult {
		auto cls = mlir::dyn_cast<mlir::rlc::ClassType>(type);
		if (not cls or not checked.insert(cls).second)
			return mlir::success();
		llvm::SmallPtrSet<mlir::Type, 4> visited;
		auto name = customLifecycleFunction(module, cls, visited);
		if (name.empty())
			return mlir::success();
		return mlir::rlc::logError(
				op,
				mlir::rlc::prettyType(cls) +
						" cannot be used in compile time functions, because the program "
						"declares " +
						mlir::rlc::withArticle(name) +
						" function for it or for one of its fields");
	};
	for (auto argument : fun.getBody().front().getArguments())
		if (check(fun, argument.getType()).failed())
			return mlir::failure();
	auto result = fun.getBody().walk([&](mlir::Operation* op) {
		for (auto value : op->getResults())
			if (check(op, value.getType()).failed())
				return mlir::WalkResult::interrupt();
		return mlir::WalkResult::advance();
	});
	return mlir::failure(result.wasInterrupted());
}

// Type checks the body of a compile time function, treating each of its type
// parameters as a template parameter. Calls to compile time functions written
// in its body are not evaluated, they are evaluated when the function is.
static mlir::LogicalResult typeCheckCompileTimeFunction(
		mlir::rlc::ModuleBuilder& builder, mlir::rlc::CompileTimeFunctionOp fun)
{
	if (fun.getTypeChecked())
		return mlir::success();

	auto fType = fun.getFunctionType();
	auto resultKind = fType.getResult(0);
	bool returnsType = mlir::isa<mlir::rlc::TypeType>(resultKind);
	bool returnsNothing = mlir::isa<mlir::rlc::VoidType>(resultKind);

	llvm::StringSet<> seenNames;
	for (auto name : fun.getArgNames())
		if (not seenNames.insert(name).second)
			return mlir::rlc::logError(
					fun, "parameter " + name + " is declared more than once");

	auto _ = builder.addSymbolTable();
	builder.getConverter().setDeferCompileTimeCalls(true);
	if (auto parameters =
					fun->getAttrOfType<mlir::ArrayAttr>("pattern_parameters"))
		for (auto type : parameters.getAsValueRange<mlir::TypeAttr>())
		{
			auto parameter = mlir::cast<mlir::rlc::TemplateParameterType>(type);
			if (!seenNames.insert(parameter.getName()).second)
				return mlir::rlc::logError(
						fun, "duplicate type parameter " + parameter.getName());
			builder.getConverter().registerType(parameter.getName(), parameter);
		}
	auto& body = fun.getBody().front();
	for (auto [argument, name, kind] :
			 llvm::zip(body.getArguments(), fun.getArgNames(), fType.getInputs()))
	{
		builder.getSymbolTable().add(name, argument);
		if (mlir::isa<mlir::rlc::TypeType>(kind))
		{
			auto parameter = mlir::rlc::TemplateParameterType::get(
					fun.getContext(), name, nullptr, mlir::Type());
			argument.setType(parameter);
			builder.getConverter().registerType(name, parameter);
			continue;
		}

		argument.setType(kind);
		// like integer template parameters, Int parameters can be used as
		// array sizes, as in T[n]
		if (mlir::isa<mlir::rlc::IntegerType>(kind))
			builder.getConverter().registerType(
					name,
					mlir::rlc::TemplateParameterType::get(
							fun.getContext(), name, nullptr, mlir::rlc::IntegerType::getInt64(fun.getContext())));
	}

	llvm::SmallVector<mlir::Operation*, 4> ops;
	for (auto& op : body.getOperations())
		ops.push_back(&op);
	for (auto* op : ops)
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	mlir::Operation* wrongReturn = nullptr;
	fun.walk([&](mlir::rlc::ReturnStatement statement) {
		if (returnsType or statement.getResult() != resultKind)
			wrongReturn = statement;
	});
	if (wrongReturn != nullptr)
		return mlir::rlc::logError(
				wrongReturn,
				"compile time function " + fun.getUnmangledName() + " must return " +
						(returnsType ? std::string("a type")
						 : returnsNothing
								 ? std::string("nothing")
								 : mlir::rlc::withArticle(mlir::rlc::prettyType(resultKind))));

	if (checkNoCustomLifecycle(fun).failed())
		return mlir::failure();

	if (auto* op = mlir::rlc::findNonEvaluableOperation(fun))
	{
		auto _ = mlir::rlc::logError(
				op, "this cannot be used in a compile time function");
		return mlir::rlc::logRemark(
				fun,
				"compile time functions can only contain variables, assignments, "
				"if statements, while loops, for loops over lists, break, continue, "
				"return statements, static_print, literals, arithmetic, "
				"comparisons, boolean operators, is expressions, field accesses and "
				"calls to compile time functions");
	}

	if (not returnsNothing and not isControlFlowTerminated(&body.front()))
		return mlir::rlc::logError(
				fun,
				returnsType
						? "compile time function must return a type on every path"
						: "compile time function must return a value on every path");

	fun.setTypeChecked(true);
	return mlir::success();
}

static mlir::LogicalResult typeCheckCompileTimeFunctions(
		mlir::ModuleOp op, bool deferUnknownTypeNames)
{
	mlir::rlc::ModuleBuilder builder(op);
	// All overloads share their value signature. Dispatch on represented
	// types happens only when the evaluator has concrete arguments.
	llvm::StringMap<llvm::SmallVector<mlir::rlc::CompileTimeFunctionOp>> seen;
	for (auto fun : op.getOps<mlir::rlc::CompileTimeFunctionOp>())
	{
		// the parser stopped before the body, and has reported why
		if (fun.getBody().empty())
			return mlir::failure();
		if (resolveTypePatterns(builder, fun, deferUnknownTypeNames).failed())
			return mlir::failure();
		// a pattern matches types that exist already
		builder.getConverter().getPendingRequirements().clear();
		if (fun->hasAttr(mlir::rlc::deferredTypeNamesAttr))
			continue;
		if (resolveCompileTimeSignature(builder, fun).failed())
			return mlir::failure();
		auto& overloads = seen[fun.getUnmangledName()];
		for (auto previous : overloads)
		{
			if (previous->getAttr("type_patterns") == fun->getAttr("type_patterns"))
			{
				auto ignored = mlir::rlc::logError(
						fun,
						"Multiple definitions of compile time function " +
								fun.getUnmangledName());
				return mlir::rlc::logRemark(previous, "Previous definition here.");
			}
			if (previous.getFunctionType() != fun.getFunctionType())
				return mlir::rlc::logError(
						fun,
						"compile time overloads must have the same parameter and result "
						"kinds");
		}
		overloads.push_back(fun);
	}
	mlir::rlc::FunctionTypeChecker checker(builder);
	for (auto fun : op.getOps<mlir::rlc::CompileTimeFunctionOp>())
		if (not fun->hasAttr("type_patterns") and
				not fun->hasAttr(mlir::rlc::deferredTypeNamesAttr) and
				checker.check(fun).failed())
			return mlir::failure();
	return mlir::success();
}

static mlir::LogicalResult typeCheckCompileTimeFunctionsBeforeActions(
		mlir::ModuleOp op)
{
	return typeCheckCompileTimeFunctions(op, true);
}

// Resolves the patterns that name types generated by actions. The functions
// resolved before actions are left as they are, but overloads are compared
// again now that all patterns are known.
static mlir::LogicalResult resolveRemainingTypePatterns(mlir::ModuleOp op)
{
	return typeCheckCompileTimeFunctions(op, false);
}

// Register patterns early so compile-time functions can refer to maps.
// Their results can name classes synthesized while checking actions.
static mlir::LogicalResult typeCheckMapBodies(mlir::ModuleOp op)
{
	mlir::rlc::ModuleBuilder builder(op);
	mlir::rlc::FunctionTypeChecker checker(builder);
	for (auto fun : op.getOps<mlir::rlc::CompileTimeFunctionOp>())
		if (auto patterns = fun->getAttrOfType<mlir::ArrayAttr>("type_patterns"))
		{
			// Action frame fields become available only after typeCheckActions.
			for (auto input : patterns.getAsValueRange<mlir::TypeAttr>())
				if (auto path = mlir::rlc::asPath(input))
				{
					llvm::SmallVector<mlir::Type> owners;
					if (failed(
									mlir::rlc::walkPath(
											path, fun.getLoc(), owners, builder.getSymbolTable())))
						return mlir::failure();
				}
			if (checker.check(fun).failed())
				return mlir::failure();
		}
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::FunctionTypeChecker::check(mlir::Operation* fun)
{
	auto [iter, inserted] = states.try_emplace(fun, State::inProgress);
	if (not inserted)
	{
		if (iter->second == State::inProgress)
			return mlir::rlc::logError(
					fun, "the type of this function depends on the function itself");
		return mlir::success(iter->second == State::checked);
	}

	mlir::LogicalResult result = mlir::success();
	if (auto casted = mlir::dyn_cast<mlir::rlc::FunctionOp>(fun))
		result = typeCheckFunctionBody(*builder, casted);
	else
		result = typeCheckCompileTimeFunction(
				*builder, mlir::cast<mlir::rlc::CompileTimeFunctionOp>(fun));
	states[fun] = result.succeeded() ? State::checked : State::failed;
	return result;
}

static bool containsUnevaluatedCall(mlir::Type type)
{
	bool found = false;
	type.walk([&](mlir::rlc::TypeCallType call) {
		if (call.getResult() == nullptr)
			found = true;
	});
	return found;
}

// Dependent calls in signatures cannot be evaluated before overloads are
// selected, which needs the signatures.
static mlir::LogicalResult checkSignaturesHaveNoDependentCalls(
		mlir::ModuleOp op)
{
	for (auto fun : op.getOps<mlir::rlc::FunctionOp>())
		if (containsUnevaluatedCall(fun.getFunctionType()))
			return mlir::rlc::logError(
					fun,
					"calls to compile time functions whose arguments depend on "
					"template parameters are only supported in the bodies of "
					"functions");
	return mlir::success();
}

// known holds the answer for the types already visited: there are few of them
// and those of classes are large.
static bool mentionsUnevaluatedCall(
		mlir::Operation* op, llvm::DenseMap<mlir::Type, bool>& known)
{
	auto isOffending = [&](mlir::Type type) {
		auto [entry, isNew] = known.try_emplace(type, false);
		if (isNew)
			entry->second = containsUnevaluatedCall(type);
		return entry->second;
	};
	bool offends = llvm::any_of(op->getResultTypes(), isOffending) or
								 llvm::any_of(op->getOperandTypes(), isOffending);
	for (auto& region : op->getRegions())
		for (auto& block : region)
			offends |= llvm::any_of(block.getArgumentTypes(), isOffending);
	for (auto attr : op->getAttrs())
		if (auto typeAttr = mlir::dyn_cast<mlir::TypeAttr>(attr.getValue()))
			offends |= isOffending(typeAttr.getValue());
	return offends;
}

// Calls to compile time functions whose arguments depend on template
// parameters are evaluated when templates are instantiated, so they can only
// appear in the bodies of template functions, where they are not used to
// select overloads.
static mlir::LogicalResult checkNoUnevaluatedCompileTimeCalls(mlir::ModuleOp op)
{
	mlir::Operation* offender = nullptr;
	llvm::DenseMap<mlir::Type, bool> known;
	op->walk<mlir::WalkOrder::PreOrder>([&](mlir::Operation* current) {
		if (mlir::isa<mlir::rlc::CompileTimeFunctionOp>(current))
			return mlir::WalkResult::skip();

		if (auto fun = mlir::dyn_cast<mlir::rlc::FunctionOp>(current))
		{
			if (containsUnevaluatedCall(fun.getFunctionType()))
			{
				offender = current;
				return mlir::WalkResult::interrupt();
			}
			if (fun.isTemplate().succeeded())
				return mlir::WalkResult::skip();
		}

		if (not mentionsUnevaluatedCall(current, known))
			return mlir::WalkResult::advance();
		offender = current;
		return mlir::WalkResult::interrupt();
	});

	if (offender == nullptr)
		return mlir::success();

	return mlir::rlc::logError(
			offender,
			"calls to compile time functions whose arguments depend on template "
			"parameters are only supported in the bodies of functions");
}

// Returns true if type, as written in source code, mentions type or one of
// the classes or aliases in compileTimeNames.
static bool mentionsCompileTimeType(
		mlir::Type type, const llvm::StringSet<>& compileTimeNames)
{
	if (type == nullptr)
		return false;
	if (mlir::isa<mlir::rlc::TypeType>(type))
		return true;
	if (auto use = mlir::dyn_cast<mlir::rlc::ScalarUseType>(type);
			use and compileTimeNames.contains(use.getReadType()))
		return true;
	bool found = false;
	type.walkImmediateSubElements(
			[](mlir::Attribute) {},
			[&](mlir::Type sub) {
				found = found or mentionsCompileTimeType(sub, compileTimeNames);
			});
	return found;
}

// Values of a class with a field declared as type, or of a type mentioning
// such a class, only exist during compilation. The functions whose signature
// mentions them become compile time functions, before any function is
// declared, so that calls to them are evaluated like the calls to the
// functions with type parameters.
static mlir::LogicalResult promoteCompileTimeFunctions(mlir::ModuleOp op)
{
	llvm::StringSet<> compileTimeNames;
	bool changed = true;
	while (changed)
	{
		changed = false;
		for (auto& entity : op.getBody()->getOperations())
		{
			llvm::StringRef name;
			bool compileTime = false;
			if (auto cls = mlir::dyn_cast<mlir::rlc::ClassDeclaration>(entity))
			{
				name = cls.getName();
				for (auto field : cls.getMemberFields())
					compileTime =
							compileTime or mentionsCompileTimeType(
																 field.getField().getType(), compileTimeNames);
			}
			else if (auto alias = mlir::dyn_cast<mlir::rlc::TypeAliasOp>(entity))
			{
				name = alias.getName();
				compileTime =
						mentionsCompileTimeType(alias.getAliased(), compileTimeNames);
			}
			if (compileTime and compileTimeNames.insert(name).second)
				changed = true;
		}
	}

	llvm::SmallVector<mlir::rlc::FunctionOp, 4> promoted;
	for (auto fun : op.getOps<mlir::rlc::FunctionOp>())
	{
		auto type = fun.getFunctionType();
		bool compileTime =
				llvm::any_of(
						type.getInputs(),
						[&](mlir::Type input) {
							return mentionsCompileTimeType(input, compileTimeNames);
						}) or
				llvm::any_of(type.getResults(), [&](mlir::Type result) {
					return mentionsCompileTimeType(result, compileTimeNames);
				});
		if (compileTime)
			promoted.push_back(fun);
	}

	mlir::IRRewriter rewriter(op.getContext());
	for (auto fun : promoted)
	{
		if (fun.getIsMemberFunction())
			return mlir::rlc::logError(
					fun, "compile time functions cannot be member functions");
		if (not fun.getTemplateParameters().empty())
			return mlir::rlc::logError(
					fun,
					"compile time functions cannot have template parameters, their "
					"type parameters already are compile time values");
		if (not fun.getPrecondition().empty())
			return mlir::rlc::logError(
					fun, "compile time functions cannot have preconditions");

		rewriter.setInsertionPoint(fun);
		auto compileTimeFun = rewriter.create<mlir::rlc::CompileTimeFunctionOp>(
				fun.getLoc(),
				fun.getUnmangledName(),
				fun.getInfo(),
				fun.getFunctionType(),
				false);
		compileTimeFun.getBody().takeBody(fun.getBody());
		if (auto comment = fun->getAttr("comment"))
			compileTimeFun->setAttr("comment", comment);
		rewriter.eraseOp(fun);
	}
	return mlir::success();
}

// Instances of classes holding types, and the types held in variables, only
// exist while compile time functions are evaluated. static_print can still
// print the result of a call returning such an instance.
static mlir::LogicalResult checkNoCompileTimeValuesAtRunTime(mlir::ModuleOp op)
{
	mlir::Operation* offender = nullptr;
	mlir::Type offendingType;
	// the answer for the types already visited, since those of classes are large
	llvm::DenseMap<mlir::Type, bool> known;
	op->walk<mlir::WalkOrder::PreOrder>([&](mlir::Operation* current) {
		if (mlir::isa<mlir::rlc::CompileTimeFunctionOp, mlir::rlc::StaticPrintOp>(
						current))
			return mlir::WalkResult::skip();
		// Nested type calls consumed by source_location disappear together
		// with their enclosing compile-time expression.
		if (auto call = mlir::dyn_cast<mlir::rlc::CompileTimeCallOp>(current))
			if (mlir::isa<mlir::rlc::TypeType>(call.getResult().getType()))
				return mlir::WalkResult::skip();
		auto check = [&](mlir::Type type) {
			if (offender != nullptr)
				return;
			auto [entry, isNew] = known.try_emplace(type, false);
			if (isNew)
				entry->second = mlir::rlc::isCompileTimeOnlyType(type);
			if (not entry->second)
				return;
			offender = current;
			offendingType = type;
		};
		for (auto result : current->getResults())
			if (not mlir::isa<mlir::rlc::ClassDeclaration, mlir::rlc::TypeAliasOp>(
							current))
				check(result.getType());
		for (auto& region : current->getRegions())
			for (auto& block : region)
				for (auto argument : block.getArguments())
					check(argument.getType());
		return offender != nullptr ? mlir::WalkResult::interrupt()
															 : mlir::WalkResult::advance();
	});
	if (offender == nullptr)
		return mlir::success();
	if (mlir::isa<mlir::rlc::TypeType>(offendingType))
		return mlir::rlc::logError(
				offender,
				"variables holding types can only be used in compile time "
				"functions");
	return mlir::rlc::logError(
			offender,
			"values of type " + mlir::rlc::prettyType(offendingType) +
					" can only be used in compile time functions");
}

namespace mlir::rlc
{
#define GEN_PASS_DEF_TYPECHECKENTITIESPASS
#include "rlc/dialect/Passes.inc"

	struct TypeCheckEntitiesPass
			: impl::TypeCheckEntitiesPassBase<TypeCheckEntitiesPass>
	{
		using impl::TypeCheckEntitiesPassBase<
				TypeCheckEntitiesPass>::TypeCheckEntitiesPassBase;
		void runOnOperation() override
		{
			using Stage = mlir::LogicalResult (*)(mlir::ModuleOp);
			const Stage stages[] = {
				mlir::rlc::declareActionTemplates,
				promoteCompileTimeFunctions,
				declareEntities,
				declareActionEntities,
				deduceEntitiesBodies,
				deduceTraitTypes,
				mlir::rlc::collectMapTraits,
				typeCheckCompileTimeFunctionsBeforeActions,
			};
			for (auto stage : stages)
			{
				if (stage(getOperation()).failed())
				{
					signalPassFailure();
					return;
				}
			}
		}
	};

#define GEN_PASS_DEF_TYPECHECKPASS
#include "rlc/dialect/Passes.inc"

	// Classes instantiated with values have long mangled names, as
	// LabelTv_54ext_7b...T. A class named by a using declaration takes the
	// name of the first one instead, in wrappers and in the symbols of its
	// functions.
	static mlir::LogicalResult nameValueTypesAfterAliases(mlir::ModuleOp module)
	{
		auto* dialect =
				module.getContext()->getLoadedDialect<mlir::rlc::RLCDialect>();
		for (auto alias : module.getOps<mlir::rlc::TypeAliasOp>())
		{
			auto cls = mlir::dyn_cast<mlir::rlc::ClassType>(alias.getAliased());
			if (not cls)
				continue;
			if (llvm::none_of(
							cls.getExplicitTemplateParameters(), [](mlir::Type argument) {
								return mlir::isa<mlir::rlc::ValueLiteralType>(argument);
							}))
				continue;
			dialect->valueTypeNames.try_emplace(cls, alias.getName().str());
		}
		return mlir::success();
	}

	static mlir::LogicalResult checkCopiesOfActionTemplates(mlir::ModuleOp module)
	{
		return checkActionTemplateCopies(module);
	}

	struct TypeCheckPass: impl::TypeCheckPassBase<TypeCheckPass>
	{
		using impl::TypeCheckPassBase<TypeCheckPass>::TypeCheckPassBase;
		void runOnOperation() override
		{
			using Stage = mlir::LogicalResult (*)(mlir::ModuleOp);
			// Action bodies may use the signatures and globals that do not depend
			// on the types generated by actions. Function bodies may use every
			// signature and global.
			const Stage stages[] = {
				resolveSignaturesBeforeActions,
				deduceActionsMainFunctionType,
				deduceGlobalTypesBeforeActions,
				mlir::rlc::typeCheckActionTemplates,
				typeCheckActions,
				resolveRemainingAliases,
				resolveRemainingTypePatterns,
				typeCheckMapBodies,
				resolveRemainingSignatures,
				checkSignaturesHaveNoDependentCalls,
				deduceRemainingGlobalTypes,
				deduceOperationTypes,
				mlir::rlc::defineValidators,
				checkTypeRequirements,
				mlir::rlc::checkActionInstanceTraits,
				deduceEnumFieldTypes,
				checkGlobalInitializationCycles,
				checkNoUnevaluatedCompileTimeCalls,
				checkNoCompileTimeValuesAtRunTime,
				checkCopiesOfActionTemplates,
				nameValueTypesAfterAliases,
			};
			for (auto stage : stages)
			{
				if (stage(getOperation()).failed())
				{
					signalPassFailure();
					return;
				}
			}
		}
	};
}	 // namespace mlir::rlc
