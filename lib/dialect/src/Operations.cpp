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
#include "rlc/dialect/EntryPoint.hpp"
#include "rlc/dialect/TypeRequirements.hpp"
#include "FunctionReferences.hpp"
#include "rlc/dialect/Operations.hpp"

#include <limits>
#include <map>
#include <set>

#include "ActionResumptions.hpp"
#include "GeneratedCode.hpp"
#include "Validators.hpp"
#include "TemplateArguments.hpp"
#include "llvm/ADT/StringSet.h"
#include "llvm/ADT/StringExtras.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/IRMapping.h"
#include "mlir/IR/OpDefinition.h"
#include "rlc/dialect/ActionLiveness.hpp"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Dialect.h"
#include "rlc/dialect/Interfaces.hpp"
#include "rlc/dialect/TemplateActions.hpp"
#include "rlc/dialect/TypeSubstitution.hpp"
#include "rlc/utils/IRange.hpp"
#define GET_OP_CLASSES
#include "./Operations.inc"

void mlir::rlc::RLCDialect::registerOperations()
{
	addOperations<
#define GET_OP_LIST
#include "./Operations.inc"
			>();
}

static mlir::LogicalResult assignActionIndices(
		mlir::rlc::ActionFunction fun, mlir::rlc::ModuleBuilder &builder)
{
	using namespace mlir::rlc;
	ActionResumptions ranges(builder);
	// Both namespaces are local to the frame, see ActionResumptions for the
	// points. Live point p occupies group slot p - 1.
	int64_t nextId = 1;
	int64_t nextPoint = ActionResumptions::firstPoint;
	llvm::DenseMap<ActionsStatement, int64_t> groups;

	auto result = fun.walk([&](ActionStatement statement) {
		statement.setId(nextId++);
		auto group = mlir::dyn_cast<ActionsStatement>(statement->getParentOp());
		if (group && groups.count(group))
		{
			statement.setResumptionPoint(groups.lookup(group));
			return mlir::WalkResult::advance();
		}

		// Reserve the entire child range once per forwarding site.
		auto width = ranges.siteWidth(statement);
		if (width > std::numeric_limits<int64_t>::max() - nextPoint)
		{
			auto _ = logError(group ? group.getOperation() : statement.getOperation(),
					"action resumption index range overflow");
			return mlir::WalkResult::interrupt();
		}
		statement.setResumptionPoint(nextPoint);
		if (group)
			groups[group] = nextPoint;
		nextPoint += width;
		return mlir::WalkResult::advance();
	});
	return mlir::failure(result.wasInterrupted());
}

static mlir::LogicalResult getFunctionsTypesGeneratedByAction(
		mlir::rlc::ModuleBuilder &builder,
		mlir::rlc::ActionFunction fun,
		llvm::SmallVector<mlir::Type, 3> &out)
{
	auto funType = builder.typeOfAction(fun);
	llvm::StringMap<std::pair<mlir::Type, mlir::Operation *>> added;
	// for each subaction invoked by this action, add it to generatedFunctions
	for (const auto &op : builder.actionStatementsOfAction(fun))
	{
		llvm::SmallVector<mlir::Type, 3> args({ funType });

		for (auto type : op->getResultTypes())
		{
			auto converted = builder.getConverter().convertType(type);
			args.push_back(converted);
		}

		auto ftype =
				mlir::FunctionType::get(op->getContext(), args, mlir::TypeRange());
		auto overloadKey = llvm::cast<mlir::rlc::ActionStatement>(op).getName();
		if (added.contains(overloadKey))
		{
			auto [previousType, previous] = added[overloadKey];
			if (previousType != ftype)
			{
				auto _ = mlir::rlc::logError(
						op,
						"Multiple definitions of actions with same name but different "
						"argument types");
				auto _2 = mlir::rlc::logRemark(
						previous,
						"previous type was " + mlir::rlc::prettyType(previousType));
				return mlir::rlc::logRemark(
						op, "current type is " + mlir::rlc::prettyType(ftype));
			}
			continue;
		}

		out.emplace_back(ftype);
		added[overloadKey] = { ftype, op };
	}
	return mlir::success();
}

std::pair<mlir::rlc::ActionFrameContent, mlir::rlc::ActionFrameContent>
mlir::rlc::ActionFunction::getFrameLists()
{
	mlir::rlc::ActionFrameContent explicitFrame;
	mlir::rlc::ActionFrameContent hiddenFrame;

	const auto &addToFrames = [&](mlir::Value value, llvm::StringRef name) {
		if (auto castedType = mlir::dyn_cast<mlir::rlc::FrameType>(value.getType()))
			explicitFrame.append(value, name);
		else
			hiddenFrame.append(value, name);
	};

	for (auto pair :
			 llvm::zip(getInfo().getArguments(), getBody().front().getArguments()))
	{
		auto name = std::get<0>(pair).getName();
		auto arg = std::get<1>(pair);
		addToFrames(arg, name);
	}

	walk([&](mlir::Operation *op) {
		if (auto casted = llvm::dyn_cast<mlir::rlc::DeclarationStatement>(op))
		{
			if (auto castedType =
							mlir::dyn_cast<mlir::rlc::FrameType>(casted.getType()))
				explicitFrame.append(casted, casted.getSymName());
		}
		else if (auto casted = llvm::dyn_cast<mlir::rlc::ActionStatement>(op))
		{
			for (auto pair :
					 llvm::zip(casted.getInfo().getArguments(), casted.getResults()))
			{
				auto name = std::get<0>(pair).getName();
				auto arg = std::get<1>(pair);
				addToFrames(arg, name);
			}
		}
	});
	return { std::move(explicitFrame), std::move(hiddenFrame) };
}

static mlir::LogicalResult setFramesBody(mlir::rlc::ActionFunction fun)
{
	llvm::SmallVector<mlir::rlc::ClassFieldAttr, 4> fields;

	llvm::SmallVector<mlir::rlc::ClassFieldAttr, 4> hiddenMembers;

	// add the implicit local variable "resume_index" to members
	fields.push_back(
			mlir::rlc::ClassFieldAttr::get(
					"resume_index", mlir::rlc::IntegerType::getInt64(fun.getContext())));

	auto frames = fun.getFrameLists();
	for (auto &entry : frames.first.valueNamePairs)
	{
		fields.push_back(
				mlir::rlc::ClassFieldAttr::get(
						entry.second.str(),
						mlir::cast<mlir::rlc::FrameType>(entry.first.getType())
								.getUnderlying()));
	}

	for (auto &entry : frames.second.valueNamePairs)
	{
		auto t = entry.first.getType();
		if (auto casted = mlir::dyn_cast<mlir::rlc::ContextType>(t))
			t = casted.getUnderlying();
		hiddenMembers.push_back(
				mlir::rlc::ClassFieldAttr::get(
						entry.second.str(), mlir::rlc::ReferenceType::get(t)));
	}

	for (auto field : fields)
	{
		bool foundRecursiveUse = false;
		field.walk([&](mlir::Type t) {
			if (t == fun.getClassType())
				foundRecursiveUse = true;
		});
		if (foundRecursiveUse)
			return mlir::rlc::logError(
					fun, "Action type contains itself, this in not allowed\n");
	}

	auto res = fun.getClassType().setBody(fields);
	assert(res.succeeded());

	// only what runs needs the members that are not visible
	if (mlir::rlc::getActionTemplate(fun))
		return mlir::success();

	auto res2 = mlir::rlc::ClassType::getIdentified(
			fun.getContext(), (fun.getClassType().getName() + "_shadow").str(), {});
	auto isOk = res2.setBody(hiddenMembers).succeeded();
	assert(isOk);
	return mlir::success();
}

/*
	Rewrites the Action Function operations in the module to include the type,
	which contains information about
	- Arguments
	- Members (arguments, declared variables, variables provided by subactions,
	resume_index)
	- Subactions
	- Preconditions
	- Body
*/

static mlir::rlc::ActionFunction deduceActionType(mlir::rlc::ActionFunction fun)
{
	auto op = fun->getParentOfType<mlir::ModuleOp>();
	mlir::rlc::ModuleBuilder builder(op);
	if (mlir::rlc::getActionTemplate(fun))
		builder.registerAction(fun);
	if (assignActionIndices(fun, builder).failed())
		return nullptr;
	mlir::IRRewriter &rewriter = builder.getRewriter();

	auto funType = builder.typeOfAction(fun);

	mlir::Type actionType = fun.getType();

	llvm::SmallVector<mlir::Type, 3> generatedFunctions;
	if (getFunctionsTypesGeneratedByAction(builder, fun, generatedFunctions)
					.failed())
		return nullptr;

	// rewrite the Action Function Operation with the generatedFunctions.
	rewriter.setInsertionPoint(fun);
	auto newAction = rewriter.create<mlir::rlc::ActionFunction>(
			fun.getLoc(),
			actionType,
			mlir::FunctionType::get(
					rewriter.getContext(),
					mlir::TypeRange({ funType }),
					mlir::TypeRange({ mlir::rlc::BoolType::get(rewriter.getContext()) })),
			generatedFunctions,
			fun.getUnmangledName(),
			fun.getInfo());
	newAction->setDiscardableAttrs(fun->getDiscardableAttrDictionary());
	newAction.getBody().takeBody(fun.getBody());
	newAction.getPrecondition().takeBody(fun.getPrecondition());
	fun.getResult().replaceAllUsesWith(newAction.getResult());
	rewriter.eraseOp(fun);

	if (setFramesBody(newAction).failed())
		return nullptr;
	return newAction;
}

static void defineGetNameFunction(
		mlir::rlc::ActionFunction function,
		mlir::rlc::ModuleBuilder &builder,
		mlir::rlc::ActionStatement statement,
		mlir::rlc::ClassType actionType)
{
	auto &rewriter = builder.getRewriter();
	auto loc = statement.getLoc();
	rewriter.setInsertionPoint(function);
	auto nameType = mlir::rlc::StringLiteralType::get(function.getContext());

	// fun get_type_name(ActionType self) { }
	//   return "<name>"
	//
	auto getName = mlir::rlc::declareGeneratedFunction(
			rewriter, loc, "get_type_name", { actionType }, { "self" }, nameType);
	mlir::rlc::startGeneratedBlock(rewriter, getName, getName.getBody());
	mlir::rlc::emitGeneratedReturn(rewriter, loc, nameType, [&]() {
		return rewriter.create<mlir::rlc::StringLiteralOp>(
				loc, statement.getName());
	});
}

static mlir::rlc::FunctionOp defineApplyFunction(
		mlir::rlc::ActionFunction function,
		mlir::rlc::ModuleBuilder &builder,
		mlir::Value action,
		mlir::rlc::ActionStatement statement,
		mlir::rlc::ClassType actionType)
{
	builder.getRewriter().setInsertionPoint(function);
	llvm::SmallVector<mlir::Type, 4> types({ actionType });
	llvm::SmallVector<llvm::StringRef, 4> names({ "self" });
	mlir::rlc::addFrameInputs(function, types, names);

	// fun apply(ActionType self, FrameType frame) { casted = can(action);
	// casted(frame, self...) }
	//   action(frame, self...)
	//
	auto applyFunction = mlir::rlc::declareGeneratedFunction(
			builder.getRewriter(), statement.getLoc(), "apply", types, names, {});

	{
		auto *preconditionBB = mlir::rlc::startGeneratedBlock(
				builder.getRewriter(), applyFunction, applyFunction.getPrecondition());
		auto canExecuteAction = builder.getRewriter().create<mlir::rlc::CanOp>(
				statement.getLoc(), action);

		llvm::SmallVector<mlir::Value, 4> args(
				std::next(preconditionBB->args_begin()), preconditionBB->args_end());
		for (auto [index, field] : llvm::enumerate(actionType.getMembers()))
		{
			auto member = builder.getRewriter().create<mlir::rlc::MemberAccess>(
					statement.getLoc(), preconditionBB->getArguments()[0], index);
			args.push_back(member);
		}

		auto result = builder.getRewriter().create<mlir::rlc::CallOp>(
				statement.getLoc(), canExecuteAction, true, args);

		builder.getRewriter().create<mlir::rlc::Yield>(
				statement.getLoc(), mlir::ValueRange({ result.getResults()[0] }));
	}

	{
		auto *bodyBB = mlir::rlc::startGeneratedBlock(
				builder.getRewriter(), applyFunction, applyFunction.getBody());

		builder.getRewriter().setInsertionPointToStart(bodyBB);

		llvm::SmallVector<mlir::Value, 4> args(
				std::next(bodyBB->args_begin()), bodyBB->args_end());
		for (auto [index, field] : llvm::enumerate(actionType.getMembers()))
		{
			auto member = builder.getRewriter().create<mlir::rlc::MemberAccess>(
					statement.getLoc(), bodyBB->getArguments()[0], index);
			args.push_back(member);
		}

		builder.getRewriter().create<mlir::rlc::CallOp>(
				statement.getLoc(), action, true, args);
		builder.getRewriter().create<mlir::rlc::Yield>(
				statement.getLoc(), mlir::ValueRange({}));
	}

	return applyFunction;
}

std::string mlir::rlc::snakeCaseToCamelCase(llvm::StringRef str)
{
	auto toReturn = str.str();

	for (size_t i = 0; i + 1 < toReturn.size(); i++)
	{
		if (toReturn[i] == '_')
			toReturn[i + 1] = llvm::toUpper(toReturn[i + 1]);
	}

	llvm::erase_if(toReturn, [](char c) { return c == '_'; });
	toReturn[0] = llvm::toUpper(toReturn[0]);
	return toReturn;
}

static void defineApplyFunctionAlternative(
		mlir::rlc::ActionFunction function,
		mlir::rlc::ModuleBuilder &builder,
		mlir::rlc::AlternativeType alternative,
		llvm::MutableArrayRef<mlir::rlc::FunctionOp> applyFunctions)
{
	builder.getRewriter().setInsertionPoint(function);
	llvm::SmallVector<mlir::Type, 4> types({ alternative });
	llvm::SmallVector<llvm::StringRef, 4> names({ "self" });
	mlir::rlc::addFrameInputs(function, types, names);

	// fun apply(ActionType self, FrameType frame) { casted = can(action);
	// casted(frame, self...) }
	//   action(frame, self...)
	//
	auto applyFunction = mlir::rlc::declareGeneratedFunction(
			builder.getRewriter(), function.getLoc(), "apply", types, names, {});

	{
		auto *preconditionBB = mlir::rlc::startGeneratedBlock(
				builder.getRewriter(), applyFunction, applyFunction.getPrecondition());

		for (auto [type, applyFunction] :
				 llvm::zip(alternative.getUnderlying(), applyFunctions))
		{
			auto orOp = builder.getRewriter().create<mlir::rlc::ShortCircuitingOr>(
					function.getLoc());
			builder.getRewriter().create<mlir::rlc::Yield>(
					function.getLoc(), mlir::ValueRange({ orOp }));
			auto orLHS = builder.getRewriter().createBlock(&orOp.getLhs());

			auto andOp = builder.getRewriter().create<mlir::rlc::ShortCircuitingAnd>(
					function.getLoc());

			builder.getRewriter().createBlock(&andOp.getLhs());

			auto actionType = mlir::cast<mlir::rlc::ClassType>(type);
			auto isOp = builder.getRewriter().create<mlir::rlc::IsOp>(
					function.getLoc(), preconditionBB->getArgument(0), actionType);
			builder.getRewriter().create<mlir::rlc::Yield>(
					function.getLoc(), mlir::ValueRange({ isOp }));
			builder.getRewriter().createBlock(&andOp.getRhs());
			auto canExecuteAction = builder.getRewriter().create<mlir::rlc::CanOp>(
					function.getLoc(), applyFunction);

			auto frame = builder.getRewriter().create<mlir::rlc::ValueUpcastOp>(
					function.getLoc(), actionType, preconditionBB->getArgument(0));

			llvm::SmallVector<mlir::Value, 4> args = { frame };
			for (auto *arg = std::next(preconditionBB->args_begin());
					 arg != preconditionBB->args_end();
					 arg++)
				args.push_back(*arg);

			auto result = builder.getRewriter().create<mlir::rlc::CallOp>(
					function.getLoc(), canExecuteAction, false, args);
			builder.getRewriter().create<mlir::rlc::Yield>(
					function.getLoc(), mlir::ValueRange({ result.getResult(0) }));
			builder.getRewriter().setInsertionPointToEnd(orLHS);
			builder.getRewriter().create<mlir::rlc::Yield>(
					function.getLoc(), mlir::ValueRange({ andOp }));
			builder.getRewriter().createBlock(&orOp.getRhs());
		}

		auto falseConstant = builder.getRewriter().create<mlir::rlc::Constant>(
				function.getLoc(), false);
		builder.getRewriter().create<mlir::rlc::Yield>(
				function.getLoc(), mlir::ValueRange({ falseConstant }));
	}

	{
		auto *bodyBB = mlir::rlc::startGeneratedBlock(
				builder.getRewriter(), applyFunction, applyFunction.getBody());

		for (auto [type, applyFunction] :
				 llvm::zip(alternative.getUnderlying(), applyFunctions))
		{
			auto actionType = mlir::cast<mlir::rlc::ClassType>(type);
			mlir::rlc::emitGeneratedIf(
					builder.getRewriter(),
					function.getLoc(),
					[&]() {
						return builder.getRewriter().create<mlir::rlc::IsOp>(
								function.getLoc(), bodyBB->getArgument(0), actionType);
					},
					[&]() {
						auto frame = builder.getRewriter().create<mlir::rlc::ValueUpcastOp>(
								function.getLoc(), actionType, bodyBB->getArgument(0));

						llvm::SmallVector<mlir::Value, 4> args = { frame };
						llvm::append_range(args, bodyBB->getArguments().drop_front());
						builder.getRewriter().create<mlir::rlc::CallOp>(
								function.getLoc(), applyFunction, false, args);
					});
		}
		builder.getRewriter().create<mlir::rlc::Yield>(function.getLoc());
	}
}

static mlir::Type declareActionStatementType(
		mlir::rlc::ActionFunction function,
		mlir::rlc::ModuleBuilder &builder,
		mlir::Value action,
		llvm::SmallVector<mlir::rlc::FunctionOp, 4> &applyFunctions)
{
	builder.getRewriter().setInsertionPoint(function);
	auto statement = mlir::dyn_cast<mlir::rlc::ActionStatement>(
			builder.actionFunctionValueToActionStatement(action).front());

	std::string name = function.getClassType().getName().str();
	name += mlir::rlc::snakeCaseToCamelCase(statement.getName());

	llvm::SmallVector<mlir::rlc::ClassFieldAttr, 4> fields;
	for (auto [name, result] :
			 llvm::zip(statement.getDeclaredNames(), statement.getResults()))
	{
		if (mlir::isa<mlir::rlc::ContextType>(result.getType()))
			continue;
		auto type = result.getType();
		if (auto casted = mlir::dyn_cast<mlir::rlc::FrameType>(type))
			type = casted.getUnderlying();
		auto field = mlir::rlc::ClassFieldAttr::get(name, type);
		fields.push_back(field);
	}

	auto type = mlir::rlc::declareGeneratedClass(
			builder.getRewriter(), statement.getLoc(), name, fields);
	auto applyFunction =
			defineApplyFunction(function, builder, action, statement, type);
	defineGetNameFunction(function, builder, statement, type);
	applyFunctions.push_back(applyFunction);

	return type;
}

using ActionGroup = llvm::SmallVector<mlir::Type, 2>;

namespace
{
	// Nested frames contribute their whole resumption range to every site
	// that awaits them, so the same choices repeat across many slots. Keep
	// one group type per distinct member list and describe the slot to group
	// mapping per frame, so its size follows the sites in the source.
	class ResumptionGroups
	{
		public:
		struct Site
		{
			int64_t point;
			int64_t width;
			mlir::rlc::ActionFunction child;
			int64_t group;
			ActionGroup validators;
		};

		ResumptionGroups(
				mlir::rlc::ModuleBuilder &builder,
				mlir::rlc::ActionResumptions &ranges,
				const llvm::StringMap<mlir::Type> &actionTypes)
				: builder(builder), ranges(ranges), actionTypes(actionTypes)
		{
		}

		void collect(mlir::rlc::ActionFunction root)
		{
			visit(root);
			// Number groups by first appearance in resumption order.
			llvm::SmallVector<int64_t> renumbered(groups.size(), -1);
			llvm::SmallVector<ActionGroup> ordered;
			llvm::DenseSet<mlir::Operation *> seen;
			number(root, renumbered, ordered, seen);
			for (auto &entry : frameSites)
				for (auto &site : entry.second)
					if (site.width == 1)
						site.group = renumbered[site.group];
			groups = std::move(ordered);
		}

		llvm::ArrayRef<ActionGroup> getGroups() const { return groups; }

		// for each group, the classes that validators_of can give there
		llvm::SmallVector<ActionGroup> getValidators() const
		{
			llvm::SmallVector<ActionGroup> validators(groups.size());
			for (auto &entry : frameSites)
				for (auto &site : entry.second)
					for (auto type : site.validators)
						if (not llvm::is_contained(validators[site.group], type))
							validators[site.group].push_back(type);
			return validators;
		}

		llvm::ArrayRef<mlir::rlc::ActionFunction> getFrames() const
		{
			return frames;
		}
		llvm::ArrayRef<Site> sitesOf(mlir::rlc::ActionFunction frame) const
		{
			return frameSites.find(frame.getOperation())->second;
		}

		private:
		mlir::rlc::ModuleBuilder &builder;
		mlir::rlc::ActionResumptions &ranges;
		const llvm::StringMap<mlir::Type> &actionTypes;
		std::map<std::vector<const void *>, int64_t> interned;
		llvm::SmallVector<ActionGroup> groups;
		llvm::SmallVector<mlir::rlc::ActionFunction> frames;
		llvm::DenseMap<mlir::Operation *, llvm::SmallVector<Site>> frameSites;

		int64_t intern(const ActionGroup &members)
		{
			std::vector<const void *> key;
			for (auto type : members)
				key.push_back(type.getAsOpaquePointer());
			llvm::sort(key);
			auto [iter, inserted] = interned.try_emplace(key, groups.size());
			if (inserted)
				groups.push_back(members);
			return iter->second;
		}

		// Forwarding preserves the action name, but can bind arguments, so
		// always use the outer frame's generated classes.
		void visit(mlir::rlc::ActionFunction function)
		{
			if (frameSites.count(function.getOperation()))
				return;
			std::map<int64_t, Site> sites;
			std::map<int64_t, ActionGroup> members;
			function.walk([&](mlir::rlc::ActionStatement statement) {
				int64_t point = statement.getResumptionPoint();
				auto width = ranges.siteWidth(statement);
				if (width > 1)
				{
					// All synthetic statements at this site forward the same child.
					if (sites.count(point))
						return;
					auto receiver = mlir::rlc::ActionResumptions::receiver(statement);
					auto action = builder.getActionOf(receiver.getType());
					auto child = action.getDefiningOp<mlir::rlc::ActionFunction>();
					visit(child);
					sites[point] = Site{ point, width, child, -1, {} };
					return;
				}

				// A simultaneous wait has one slot containing all forwarded actions.
				auto type = actionTypes.lookup(statement.getName());
				assert(type);
				auto &group = members[point];
				if (!llvm::is_contained(group, type))
					group.push_back(type);
				auto &site =
						sites.try_emplace(point, Site{ point, 1, nullptr, -1, {} })
								.first->second;
				for (auto type : mlir::rlc::validatorsOfStatement(statement))
					if (not llvm::is_contained(site.validators, type))
						site.validators.push_back(type);
			});

			auto &result = frameSites[function.getOperation()];
			for (auto &[point, site] : sites)
			{
				if (site.width == 1)
					site.group = intern(members[point]);
				result.push_back(site);
			}
			frames.push_back(function);
		}

		void number(
				mlir::rlc::ActionFunction function,
				llvm::MutableArrayRef<int64_t> renumbered,
				llvm::SmallVectorImpl<ActionGroup> &ordered,
				llvm::DenseSet<mlir::Operation *> &seen)
		{
			// Every group of a frame was numbered the first time it was seen.
			if (!seen.insert(function.getOperation()).second)
				return;
			for (auto &site : frameSites[function.getOperation()])
			{
				if (site.width > 1)
				{
					number(site.child, renumbered, ordered, seen);
					continue;
				}
				if (renumbered[site.group] != -1)
					continue;
				renumbered[site.group] = ordered.size();
				ordered.push_back(groups[site.group]);
			}
		}
	};
}	 // namespace

// Emits the function from a live resumption index of the frame to the index
// of its group in the squashed alternative, or -1 when nothing is awaited.
static void defineResumptionGroupFunctions(
		mlir::rlc::ActionFunction root,
		mlir::rlc::ModuleBuilder &builder,
		const ResumptionGroups &groups,
		mlir::Type resumptionType)
{
	auto &rewriter = builder.getRewriter();
	auto *context = root.getContext();
	auto loc = root.getLoc();
	auto intType = mlir::rlc::IntegerType::getInt64(context);
	auto rootName = root.getClassType().getName();

	llvm::DenseMap<mlir::Operation *, mlir::rlc::FunctionOp> functions;
	auto declarations = rewriter.saveInsertionPoint();
	for (auto frame : groups.getFrames())
	{
		// Creating a body moves the insertion point into it.
		rewriter.restoreInsertionPoint(declarations);
		bool isRoot = frame == root;
		llvm::SmallVector<mlir::Type, 2> inputs;
		llvm::SmallVector<llvm::StringRef, 2> names;
		if (isRoot)
		{
			inputs.push_back(resumptionType);
			names.push_back("groups");
		}
		inputs.push_back(intType);
		names.push_back("resume_index");
		auto name = isRoot ? std::string("resumption_group")
											 : ("_resumption_group_" + rootName + "_" +
													frame.getClassType().getName())
														 .str();
		auto function = mlir::rlc::declareGeneratedFunction(
				rewriter, loc, name, inputs, names, intType);
		mlir::rlc::startGeneratedBlock(rewriter, function, function.getBody());
		functions[frame.getOperation()] = function;
	}

	const auto emitReturn = [&](llvm::function_ref<mlir::Value()> value) {
		mlir::rlc::emitGeneratedReturn(rewriter, loc, intType, value);
	};

	for (auto frame : groups.getFrames())
	{
		auto function = functions[frame.getOperation()];
		auto *body = &function.getBody().front();
		auto index = body->getArguments().back();
		auto sites = groups.sitesOf(frame);
		for (size_t i = 0; i < sites.size();)
		{
			// Merge adjacent single slots that share a group into one range.
			auto site = sites[i];
			auto end = site.point + site.width;
			size_t next = i + 1;
			if (site.width == 1)
				while (next < sites.size() and sites[next].width == 1 and
							 sites[next].point == end and sites[next].group == site.group)
				{
					end++;
					next++;
				}

			rewriter.setInsertionPointToEnd(body);
			mlir::rlc::emitGeneratedIf(
					rewriter,
					loc,
					[&]() {
						return mlir::rlc::emitIsInRange(
								rewriter, loc, index, site.point, end);
					},
					[&]() {
						emitReturn([&]() -> mlir::Value {
							if (site.width == 1)
								return rewriter.create<mlir::rlc::Constant>(loc, site.group);
							// The child numbers its own points, see
							// ActionResumptions::childIndex.
							auto offset = rewriter.create<mlir::rlc::Constant>(
									loc, mlir::rlc::ActionResumptions::childOffset(site.point));
							auto local = rewriter.create<mlir::rlc::SubOp>(loc, index, offset);
							auto callee = functions[site.child.getOperation()];
							auto call = rewriter.create<mlir::rlc::CallOp>(
									loc, callee.getResult(), false, mlir::ValueRange({ local }));
							return call.getResult(0);
						});
					});
			i = next;
		}

		rewriter.setInsertionPointToEnd(body);
		emitReturn([&]() -> mlir::Value {
			return rewriter.create<mlir::rlc::Constant>(loc, int64_t(-1));
		});
	}
}

// @classes exposes the flat action set, a second alternative with one member
// for each distinct group of choices a frame can wait on, and
// resumption_group, which maps a live resumption index to that member.
static mlir::LogicalResult declareActionTypes(
		mlir::rlc::ActionFunction function, mlir::rlc::ModuleBuilder &builder)
{
	builder.getRewriter().setInsertionPoint(function);
	auto templateParameter = mlir::rlc::TemplateParameterType::get(
			function.getContext(), "T", nullptr, mlir::Type());
	auto trait = builder.getRewriter().create<mlir::rlc::TraitDefinition>(
			function.getLoc(),
			mlir::rlc::TraitMetaType::get(
					function.getContext(),
					(function.getClassType().getName() + "Action").str(),
					{ templateParameter },
					{ mlir::FunctionType::get(
							function.getContext(),
							{ templateParameter, function.getClassType() },
							{}) },
					{ builder.getRewriter().getStringAttr("apply") },
					{ builder.getRewriter().getStrArrayAttr({ "self" }) }));
	mlir::rlc::markSynthetic(trait);

	llvm::SmallVector<mlir::Type, 4> declaredTypes;
	llvm::SmallVector<mlir::rlc::FunctionOp, 4> applyFunctions;
	llvm::StringMap<mlir::Type> actionTypes;
	auto names = builder.actionNames(function.getResult());
	for (auto [action, name] : llvm::zip_equal(function.getActions(), names))
	{
		auto declaredType =
				declareActionStatementType(function, builder, action, applyFunctions);
		declaredTypes.push_back(declaredType);
		actionTypes[name] = declaredType;
	}

	builder.getRewriter().setInsertionPoint(function);

	if (declaredTypes.empty())
		return mlir::success();

	auto name = function.getClassType().getName();
	auto alternative = mlir::rlc::declareGeneratedAlternative(
			builder.getRewriter(), function.getLoc(), ("Any" + name + "Action").str(), declaredTypes);

	mlir::rlc::ActionResumptions ranges(builder);
	ResumptionGroups groups(builder, ranges, actionTypes);
	groups.collect(function);
	llvm::SmallVector<mlir::Type> alternatives;
	for (auto [index, members] : llvm::enumerate(groups.getGroups()))
	{
		assert(!members.empty());
		auto groupName = (name + "ActionGroup" + llvm::Twine(index)).str();
		alternatives.push_back(mlir::rlc::AlternativeType::get(
				function.getContext(), members, groupName));
	}
	auto resumption = mlir::rlc::declareGeneratedAlternative(
			builder.getRewriter(), function.getLoc(), ("Resumption" + name + "Action").str(), alternatives);
	function->setAttr(mlir::rlc::anyActionTypeAttr, mlir::TypeAttr::get(alternative));
	function->setAttr(mlir::rlc::resumptionTypeAttr, mlir::TypeAttr::get(resumption));
	builder.getRewriter().setInsertionPoint(function);
	defineResumptionGroupFunctions(function, builder, groups, resumption);
	mlir::rlc::declareValidatorsOf(
			function,
			builder.getRewriter(),
			declaredTypes,
			alternative,
			groups.getValidators());
	builder.getRewriter().setInsertionPoint(function);

	defineApplyFunctionAlternative(
			function, builder, alternative, applyFunctions);

	return mlir::success();
}

// A loop that waited in the template can have nothing to wait for in a copy.
static void warnLoopsWithoutActions(
		mlir::rlc::ActionFunction copy, mlir::rlc::ActionInstance instance)
{
	copy.walk([&](mlir::Operation *loop) {
		if (not loop->hasAttr(mlir::rlc::droppedSubActionAttr))
			return;
		loop->removeAttr(mlir::rlc::droppedSubActionAttr);
		bool waits = false;
		loop->walk([&](mlir::rlc::ActionStatement) { waits = true; });
		if (waits)
			return;
		mlir::emitWarning(loop->getLoc())
				<< "this loop has no actions in " << instance.getName();
		mlir::emitRemark(instance.getLoc())
				<< instance.getName() << " is declared here";
	});
}

static bool hasSubActions(mlir::rlc::ActionFunction fun)
{
	return fun
			.walk([](mlir::rlc::SubActionStatement) {
				return mlir::WalkResult::interrupt();
			})
			.wasInterrupted();
}

static mlir::rlc::ActionFunction typeCheckActionBody(
		mlir::rlc::ActionFunction fun, mlir::rlc::ValueTable *parentSymbolTable);

mlir::rlc::ActionFunction mlir::rlc::detail::typeCheckAction(
		mlir::rlc::ActionFunction fun, mlir::rlc::ValueTable *parentSymbolTable)
{
	auto instance = getActionInstance(fun);
	auto checked = typeCheckActionBody(fun, parentSymbolTable);
	if (not instance)
		return checked;
	if (not checked)
	{
		auto remark = mlir::emitRemark(instance.getLoc())
									<< "in " << instance.getName() << ", declared here";
		if (auto unmet = unmetTraitOf(instance))
			remark << ", because " << *unmet;
		return checked;
	}
	if (checked.getActions().empty())
	{
		auto _ = logError(
				instance,
				instance.getName().str() +
						" has no actions: " + instance.getTemplateName().str() +
						" has none of its own, and neither do its arguments");
		return nullptr;
	}
	warnLoopsWithoutActions(checked, instance);
	return checked;
}

static mlir::rlc::ActionFunction typeCheckActionBody(
		mlir::rlc::ActionFunction fun, mlir::rlc::ValueTable *parentSymbolTable)
{
	using namespace mlir::rlc;
	bool isTemplate = static_cast<bool>(getActionTemplate(fun));
	bool emitClasses = fun->hasAttr("emit_classes");
	if (fun.getUnmangledName() == "init")
	{
		auto _ = logError(
				fun,
				"Actions cannot be called init, that is a reserved name, use a "
				"different one");
		return nullptr;
	}
	if (fun.getUnmangledName() == "drop")
	{
		auto _ = logError(
				fun,
				"Actions cannot be called drop, that is a reserved name, use a "
				"different one");
		return nullptr;
	}
	if (fun.getUnmangledName() == "assign")
	{
		auto _ = logError(
				fun,
				"Actions cannot be called assign, that is a reserved name, use a "
				"different one");
		return nullptr;
	}
	// checked before creating the builder, which visits the whole module, since
	// every action asks for this again after each one that is type checked
	if (auto type = mlir::dyn_cast<mlir::rlc::ClassType>(fun.getResultTypes()[0]);
			type and type.isInitialized())
		return fun;

	mlir::rlc::ModuleBuilder builder(
			fun->getParentOfType<mlir::ModuleOp>(), parentSymbolTable);
	if (isTemplate)
		builder.registerAction(fun);

	builder.getRewriter().setInsertionPointToStart(&fun.getBody().front());
	if (mlir::isa<mlir::rlc::UnderTypeCheckMarker>(fun.getBody().front().front()))
	{
		auto _ = logError(
				fun,
				"Found recursive call path involving Action Declaration. This is not "
				"allowed since would actions frame of infinite size");
		return nullptr;
	}

	builder.getRewriter().create<mlir::rlc::UnderTypeCheckMarker>(fun.getLoc());

	auto _ = builder.addSymbolTable();
	bindActionTemplateParameters(fun, builder);
	if (mlir::rlc::typeCheck(*fun.getOperation(), builder).failed())
		return nullptr;

	// remove the marker
	fun.getBody().front().front().erase();

	auto newF = deduceActionType(fun);
	if (not newF)
		return nullptr;

	// what runs are the copies, which have the actions of its parameters too
	if (isTemplate and hasSubActions(newF))
		return newF;

	mlir::IRRewriter rewriter(newF.getContext());
	if (not isTemplate)
		mlir::rlc::declareValidators(newF, rewriter);

	if (emitClasses)
	{
		mlir::rlc::ModuleBuilder builder2(
				newF->getParentOfType<mlir::ModuleOp>(), parentSymbolTable);
		if (declareActionTypes(newF, builder2).failed())
			return nullptr;
	}

	// the caller reports it for a copy
	if (newF.getActions().empty() and not getActionInstance(newF))
	{
		auto _ = logError(
				newF, "Actions cannot have 0 actions, turn it into a function instead");
		return nullptr;
	}

	return newF;
}

static llvm::SmallVector<mlir::Operation *, 4> ops(mlir::Region &region)
{
	llvm::SmallVector<mlir::Operation *, 4> toReturn;
	for (auto &op : region.getOps())
		toReturn.push_back(&op);

	return toReturn;
}

::mlir::LogicalResult mlir::rlc::CallOp::verifySymbolUses(
		::mlir::SymbolTableCollection &symbolTable)
{
	return LogicalResult::success();
}

mlir::MutableOperandRange
mlir::rlc::ExplicitConstructOp::getArgOperandsMutable()
{
	return mlir::MutableOperandRange(*this, 0, 0);
}

/// Get the argument operands to the called function.
mlir::OperandRange mlir::rlc::ExplicitConstructOp::getArgOperands()
{
	return getArgOperandsMutable();
}

mlir::CallInterfaceCallable
mlir::rlc::ExplicitConstructOp::getCallableForCallee()
{
	return getInitializer();
}

void mlir::rlc::ExplicitConstructOp::setCalleeFromCallable(
		mlir::CallInterfaceCallable callee)
{
	(*this)->setOperand(0, callee.get<mlir::Value>());
}

::mlir::LogicalResult mlir::rlc::ArrayCallOp::verifySymbolUses(
		::mlir::SymbolTableCollection &symbolTable)
{
	return LogicalResult::success();
}

mlir::LogicalResult mlir::rlc::ContinueStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (not getOperation()->getParentOfType<mlir::rlc::WhileStatement>() and
			not getOperation()->getParentOfType<mlir::rlc::ForLoopStatement>())
	{
		return mlir::rlc::logError(
				*this,
				"Continue statement cannot be used outside of a while or for "
				"statement");
	}
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::BreakStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (not getOperation()->getParentOfType<mlir::rlc::WhileStatement>() and
			not getOperation()->getParentOfType<mlir::rlc::ForLoopStatement>())
	{
		return mlir::rlc::logError(
				*this,
				"Break statement cannot be used outside of a while or for statement");
	}
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::TypeAliasOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	builder.getConverter().setErrorLocation(getLoc());
	auto deducedType = builder.getConverter().convertType(getAliased());
	if (not deducedType)
	{
		return mlir::rlc::logError(
				*this, "right hand of using is not a valid type");
	}
	if (getShugarizedType().has_value())
	{
		auto shugarized =
				builder.getConverter().shugarizedConvertType(getAliased());
		if (shugarized == nullptr)
			return mlir::failure();
		this->setShugarizedTypeAttr(getShugarizedType()->replaceType(shugarized));
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::AlternativeType>(deducedType))
	{
		deducedType = mlir::rlc::AlternativeType::get(
				casted.getContext(), casted.getUnderlying(), getName());
	}

	builder.getConverter().registerType(
			getName(), mlir::rlc::AliasType::get(getName(), deducedType));
	this->setAliased(deducedType);
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::IsOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::UncheckedCanOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	for (auto *child : ops(getBody()))
	{
		if (mlir::rlc::typeCheck(*child, builder).failed())
			return mlir::failure();
	}

	if (getBody().front().empty())
	{
		return mlir::rlc::logError(
				*this, "can expressions can only refer to a function call");
	}
	auto call = mlir::dyn_cast<mlir::rlc::CallOp>(getBody().front().back());
	if (call == nullptr)
	{
		return mlir::rlc::logError(
				*this, "can expressions can only refer to a function call");
	}

	while (not getBody().front().empty())
		getBody().front().front().moveBefore(*this);

	builder.getRewriter().setInsertionPoint(call);
	auto properCanOp = builder.getRewriter().create<mlir::rlc::CanOp>(
			getLoc(), call.getCallee());
	auto newCall = builder.getRewriter().create<mlir::rlc::CallOp>(
			call.getLoc(), properCanOp, call.getIsMemberCall(), call.getArgs());
	newCall.setWrittenTemplateArgumentsAttr(
			call.getWrittenTemplateArgumentsAttr());
	if (call.getNumResults() == 1)
	{
		call.replaceAllUsesWith(newCall.getResults());
	}
	call.erase();
	replaceAllUsesWith(newCall.getResults()[0]);
	erase();

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::AssertOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (!mlir::isa<mlir::rlc::BoolType>(getAssertion().getType()))
	{
		return logError(
				getOperation(), "assert must have a expression of type bool");
	}
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::Comment::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::Import::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::BracketsOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	getResult().setType(getInput().getType());
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::UnderTypeCheckMarker::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

size_t mlir::rlc::SubActionStatement::forwardedArgsCount()
{
	return mlir::dyn_cast<mlir::rlc::Yield>(getForwardedArgs().front().back())
			.getArguments()
			.size();
}

namespace mlir::rlc
{

	static mlir::Value make_frame_access(
			mlir::rlc::SubActionStatement statement,
			mlir::Value frameInYield,
			mlir::IRRewriter &rewiter,
			mlir::Type underlyingType,
			mlir::Type alternativeEntry = nullptr)
	{
		mlir::IRMapping mapping;
		for (auto &op : llvm::drop_end(statement.getBody().front().getOperations()))
			rewiter.clone(op, mapping);

		mlir::Value frame = mapping.getValueMap().contains(frameInYield)
														? mapping.getValueMap().at(frameInYield)
														: frameInYield;

		auto cast = rewiter.create<mlir::rlc::StorageCast>(
				statement.getLoc(), underlyingType, frame);
		if (!alternativeEntry)
			return cast;

		return rewiter.create<mlir::rlc::ValueUpcastOp>(
				statement.getLoc(), alternativeEntry, cast);
	};

	static mlir::LogicalResult emitSubActionsInvocations(
			mlir::rlc::ModuleBuilder &builder,
			mlir::IRRewriter &rewiter,
			mlir::rlc::ActionFunction parent,
			mlir::ValueRange frames,
			mlir::rlc::SubActionStatement statement,
			mlir::Location loc,
			mlir::Type activeAlternativeType)
	{
		size_t countTotalActions = 0;
		llvm::SmallVector<mlir::rlc::ActionFunction, 2> actionFunctions;
		for (auto frame : frames)
		{
			mlir::Type underlying = decayCtxFrmType(frame.getType());
			auto actionFunction =
					builder
							.getActionOf(
									activeAlternativeType ? activeAlternativeType : underlying)
							.getDefiningOp<mlir::rlc::ActionFunction>();
			actionFunctions.push_back(actionFunction);
			countTotalActions += actionFunction.getActions().size();
		}

		auto actions =
				rewiter.create<mlir::rlc::ActionsStatement>(loc, countTotalActions);
		size_t currentActionSlot = 0;
		for (auto [frameIndex, frame] : llvm::enumerate(frames))
		{
			mlir::Type underlying = decayCtxFrmType(frame.getType());
			auto actionFunction = actionFunctions[frameIndex];
			llvm::SmallVector<mlir::Value, 2> actionValues =
					actionFunction.getActions();

			for (size_t i = 0; i < actionValues.size(); i++)
			{
				auto *bb = rewiter.createBlock(
						&actions.getActions()[currentActionSlot],
						actions.getActions()[currentActionSlot].begin());
				currentActionSlot++;
				rewiter.setInsertionPoint(bb, bb->begin());
				mlir::Value toCall = actionValues[i];
				mlir::rlc::ActionStatement referred =
						mlir::cast<mlir::rlc::ActionStatement>(
								*builder.actionFunctionValueToActionStatement(toCall)[0]);

				llvm::SmallVector<mlir::Type, 4> resultTypes;
				llvm::SmallVector<mlir::Location, 4> resultLoc;
				llvm::SmallVector<mlir::rlc::FunctionArgumentAttr> nameAttrs;

				for (auto arg :
						 llvm::zip(parent.getArgumentTypes(), parent.getArgNames()))
				{
					auto type = std::get<0>(arg);
					if (mlir::isa<mlir::rlc::ContextType>(type))
					{
						resultTypes.push_back(type);
						nameAttrs.push_back(
								mlir::rlc::FunctionArgumentAttr::get(
										type.getContext(), std::get<1>(arg), nullptr, nullptr));
						resultLoc.push_back(parent.getLoc());
					}
				}
				size_t contextArgsCount = resultTypes.size();
				if (statement.forwardedArgsCount() > referred.getResultTypes().size())
				{
					return mlir::rlc::logError(
							statement.getOperation(),
							(llvm::Twine("subaction statements is trying to forward ") +
							 llvm::Twine(statement.forwardedArgsCount()) +
							 llvm::Twine(" arguments, but the invoked action only accepts ") +
							 llvm::Twine(referred.getResultTypes().size()))
									.str());
				}

				for (auto type : llvm::drop_begin(
								 referred.getResultTypes(), statement.forwardedArgsCount()))
				{
					if (auto casted = mlir::dyn_cast<mlir::rlc::FrameType>(type))
						resultTypes.push_back(casted.getUnderlying());
					else
						resultTypes.push_back(type);
					resultLoc.push_back(actions.getLoc());
				}

				for (auto arg : llvm::drop_begin(
								 referred.getInfo().getArguments(),
								 statement.forwardedArgsCount()))
				{
					nameAttrs.push_back(arg);
				}

				auto fixed = rewiter.create<mlir::rlc::ActionStatement>(
						referred.getLoc(),
						resultTypes,
						referred.getName(),
						mlir::rlc::FunctionInfoAttr::get(referred.getContext(), nameAttrs),
						referred.getId(),
						referred.getResumptionPoint());
				markSynthetic(fixed);

				auto *newBody = rewiter.createBlock(
						&fixed.getPrecondition(),
						fixed.getPrecondition().begin(),
						resultTypes,
						resultLoc);
				mlir::IRMapping mapping;
				for (auto &op : statement.getForwardedArgs().front())
					rewiter.clone(op, mapping);
				auto terminator =
						mlir::dyn_cast<mlir::rlc::Yield>(mapping.getOperationMap().at(
								statement.getForwardedArgs().front().getTerminator()));

				llvm::SmallVector<mlir::Value, 4> canArgs(
						terminator.getArguments().begin(), terminator.getArguments().end());
				for (auto [forwardedArg, toCallArg] :
						 llvm::zip_first(canArgs, referred.getResultTypes()))
				{
					if (forwardedArg.getType() != mlir::rlc::decayCtxFrmType(toCallArg))
					{
						return logError(
								statement.getOperation(),
								"forwarded arg type missmatch, expected: " +
										prettyType(toCallArg) + " got " +
										prettyType(decayCtxFrmType(forwardedArg.getType())));
					}
				}
				terminator.erase();

				for (auto arg :
						 llvm::drop_begin(newBody->getArguments(), contextArgsCount))
					canArgs.push_back(arg);

				canArgs.insert(
						canArgs.begin(),
						make_frame_access(
								statement, frame, rewiter, underlying, activeAlternativeType));

				auto casted =
						rewiter.create<mlir::rlc::CanOp>(actions.getLoc(), toCall);
				auto result = rewiter.create<mlir::rlc::CallOp>(
						actions.getLoc(), casted, false, canArgs);
				rewiter.create<mlir::rlc::Yield>(
						actions.getLoc(), mlir::ValueRange({ result.getResult(0) }));
				rewiter.setInsertionPointAfter(fixed);
				auto expression =
						rewiter.create<mlir::rlc::ExpressionStatement>(fixed.getLoc());

				// yield of the action statements
				rewiter.create<mlir::rlc::Yield>(actions.getLoc());

				rewiter.createBlock(&expression.getBody());

				mlir::IRMapping mapping2;
				for (auto &op : statement.getForwardedArgs().front())
					rewiter.clone(op, mapping2);
				terminator =
						mlir::dyn_cast<mlir::rlc::Yield>(mapping2.getOperationMap().at(
								statement.getForwardedArgs().front().getTerminator()));

				llvm::SmallVector<mlir::Value, 4> args(
						terminator.getArguments().begin(), terminator.getArguments().end());
				terminator.erase();
				for (auto result :
						 llvm::drop_begin(fixed.getResults(), contextArgsCount))
					args.push_back(result);

				args.insert(
						args.begin(),
						make_frame_access(
								statement, frame, rewiter, underlying, activeAlternativeType));

				rewiter.create<mlir::rlc::CallOp>(
						actions.getLoc(), toCall, false, args);

				// yield for the expression statement
				rewiter.create<mlir::rlc::Yield>(actions.getLoc());
			}
			rewiter.setInsertionPointAfter(actions);
		}
		return mlir::success();
	}

	static mlir::LogicalResult emitSubActionsInvocations(
			mlir::rlc::ModuleBuilder &builder,
			mlir::IRRewriter &rewiter,
			mlir::rlc::ActionFunction parent,
			mlir::ValueRange frames,
			mlir::rlc::SubActionStatement statement,
			mlir::Location loc)
	{
		auto frameTypes = frames.getTypes();
		auto alterantiveFrames =
				mlir::dyn_cast<mlir::rlc::AlternativeType>(frameTypes[0]);
		// if the argument is directly the coroutine frames, just emit
		// the actions for those
		if (not alterantiveFrames or frameTypes.size() != 1)
			return emitSubActionsInvocations(
					builder,
					rewiter,
					parent,
					frames,
					statement,
					statement.getLoc(),
					nullptr);
		// otherwise emit the switch that depending on
		// the current active alternative, resolves that entry of the alternative
		for (auto alternative : alterantiveFrames.getUnderlying())
		{
			auto ifStmt = rewiter.create<mlir::rlc::IfStatement>(statement.getLoc());
			rewiter.createBlock(&ifStmt.getCondition());
			auto isOp = rewiter.create<mlir::rlc::IsOp>(
					statement.getLoc(),
					make_frame_access(
							statement, frames[0], rewiter, decayCtxFrmType(frameTypes[0])),
					alternative);

			rewiter.create<mlir::rlc::Yield>(
					statement.getLoc(), mlir::ValueRange({ isOp }));
			auto *bb1 = rewiter.createBlock(&ifStmt.getTrueBranch());
			rewiter.create<mlir::rlc::Yield>(statement.getLoc());
			rewiter.setInsertionPointToStart(bb1);
			if (emitSubActionsInvocations(
							builder,
							rewiter,
							parent,
							frames,
							statement,
							statement.getLoc(),
							alternative)
							.failed())
				return mlir::failure();
			auto *bb = rewiter.createBlock(&ifStmt.getElseBranch());
			rewiter.create<mlir::rlc::Yield>(statement.getLoc());
			rewiter.setInsertionPointToStart(bb);
		}
		return mlir::success();
	}

	// Whether subaction waits for the moves of a value of this type.
	static bool waitsForActions(ModuleBuilder &builder, mlir::Type type)
	{
		if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
			return llvm::all_of(alternative.getUnderlying(), [&](mlir::Type member) {
				return builder.isClassOfAction(member);
			});
		return builder.isClassOfAction(type);
	}

	static bool isPartlyAction(ModuleBuilder &builder, mlir::Type type)
	{
		auto alternative = mlir::dyn_cast<AlternativeType>(type);
		return alternative and
					 llvm::any_of(alternative.getUnderlying(), [&](mlir::Type member) {
						 return builder.isClassOfAction(member);
					 });
	}

	// Emits before the statement those of its expressions that are not
	// actions, without what only the others need.
	static void evaluateOnce(
			mlir::IRRewriter &rewriter,
			SubActionStatement statement,
			llvm::ArrayRef<mlir::Value> values)
	{
		llvm::SetVector<mlir::Operation *> needed;
		for (auto value : values)
			if (auto *op = value.getDefiningOp())
				needed.insert(op);
		for (size_t i = 0; i < needed.size(); i++)
			needed[i]->walk([&](mlir::Operation *inner) {
				for (auto operand : inner->getOperands())
					if (auto *op = operand.getDefiningOp();
							op and op->getBlock() == &statement.getBody().front())
						needed.insert(op);
			});

		rewriter.setInsertionPoint(statement);
		auto expression = ExpressionStatement::create(rewriter, statement.getLoc());
		rewriter.createBlock(&expression.getBody());
		mlir::IRMapping mapping;
		for (auto &op : statement.getBody().front())
			if (needed.contains(&op))
				rewriter.clone(op, mapping);
		Yield::create(rewriter, statement.getLoc());
	}

	static mlir::Value emitVarDecl(
			mlir::IRRewriter &rewiter,
			mlir::rlc::ModuleBuilder &builder,
			mlir::rlc::SubActionStatement statement,
			mlir::Type underlyingType)
	{
		if (statement.getName().empty())
			return nullptr;
		rewiter.setInsertionPoint(statement);
		auto varDecl = rewiter.create<mlir::rlc::DeclarationStatement>(
				statement.getLoc(),
				mlir::rlc::FrameType::get(underlyingType),
				statement.getName());
		markSynthetic(varDecl.getOperation());
		varDecl.getBody().takeBody(statement.getBody());
		builder.getSymbolTable().add(statement.getName(), varDecl);
		rewiter.createBlock(&statement.getBody());
		rewiter.create<mlir::rlc::Yield>(
				statement.getLoc(), mlir::ValueRange({ varDecl }));
		return varDecl.getResult();
	}
}	 // namespace mlir::rlc

// Type checks the action function that has type as frame, if there is one and
// it was not done yet, because it can be written later in the file.
static mlir::LogicalResult checkActionOf(
		mlir::rlc::ModuleBuilder &builder, mlir::Type type)
{
	auto casted = mlir::dyn_cast<mlir::rlc::ClassType>(type);
	if (not casted or not builder.isClassOfAction(casted))
		return mlir::success();

	auto actionFunction =
			builder.getActionOf(casted).getDefiningOp<mlir::rlc::ActionFunction>();

	builder.removeActionFromRootTable(actionFunction);
	builder.removeAction(actionFunction);
	auto newF = mlir::rlc::detail::typeCheckAction(
			actionFunction, &builder.getRootTable());
	if (not newF)
		return mlir::failure();

	builder.addActionToRootTable(newF);
	// Type checking an action replaces it, and first does so to those it
	// uses, which this builder still knows as the erased ones.
	if (newF != actionFunction)
		builder.registerAllActions();
	else
		builder.registerAction(newF);
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::SubActionStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto parent = getOperation()->getParentOfType<mlir::rlc::ActionFunction>();
	if (not parent)
		return mlir::rlc::logError(
				*this, "SubAction statements can only appear in Action Functions");
	for (auto *child : ops(getForwardedArgs()))
	{
		if (mlir::rlc::typeCheck(*child, builder).failed())
			return mlir::failure();
	}

	for (auto *child : ops(getBody()))
	{
		if (mlir::rlc::typeCheck(*child, builder).failed())
			return mlir::failure();
	}

	mlir::rlc::Yield yield =
			mlir::cast<mlir::rlc::Yield>(getBody().front().getTerminator());
	bool isInTemplate = static_cast<bool>(getActionTemplate(parent));
	bool isInCopy = static_cast<bool>(getActionInstance(parent));
	bool dependsOnParameters = false;
	llvm::SmallVector<mlir::Value, 2> frames;
	llvm::SmallVector<mlir::Value, 2> notActions;
	for (auto frameVar : yield.getArguments())
	{
		if (isInTemplate and isTemplateType(frameVar.getType()).succeeded())
		{
			dependsOnParameters = true;
			continue;
		}
		llvm::SmallVector<mlir::Type, 2> types({ frameVar.getType() });
		if (auto alternative = mlir::dyn_cast<AlternativeType>(types.front()))
			types.assign(
					alternative.getUnderlying().begin(),
					alternative.getUnderlying().end());
		for (auto type : types)
			if (checkActionOf(builder, type).failed())
				return mlir::failure();
		if (waitsForActions(builder, frameVar.getType()))
			frames.push_back(frameVar);
		else if (isInCopy and not isPartlyAction(builder, frameVar.getType()))
			notActions.push_back(frameVar);
		else
		{
			return logError(
					*this,
					"Subaction statement must refer to a action, not a " +
							prettyType(frameVar.getType()));
		}
	}

	// Frames of the same type wait for the same actions, so a call would not
	// tell which of them it advances.
	if (not getRunOnce())
	{
		llvm::SmallPtrSet<mlir::Type, 2> seen;
		for (auto frameVar : yield.getArguments())
		{
			auto type = decayCtxFrmType(frameVar.getType());
			if (not seen.insert(type).second)
				return logError(
						*this,
						"subaction* cannot list two frames of the same type " +
								prettyType(type));
		}
	}

	mlir::IRRewriter &rewiter = builder.getRewriter();

	// what its parameters are is known in the copies of the template
	if (dependsOnParameters)
	{
		emitVarDecl(
				rewiter, builder, *this, yield.getArguments().front().getType());
		return mlir::success();
	}

	if (not notActions.empty())
	{
		for (auto *loop = getOperation()->getParentOp(); loop != parent;
				 loop = loop->getParentOp())
			if (mlir::isa<WhileStatement, ForLoopStatement, ForFieldStatement>(loop))
				loop->setAttr(droppedSubActionAttr, rewiter.getUnitAttr());
		if (getName().empty())
			evaluateOnce(rewiter, *this, notActions);
		if (frames.empty())
		{
			emitVarDecl(rewiter, builder, *this, notActions.front().getType());
			erase();
			return mlir::success();
		}
		rewiter.setInsertionPoint(yield);
		auto newYield = Yield::create(rewiter, yield.getLoc(), frames);
		yield.erase();
		yield = newYield;
	}

	// emit the var decl if the subaction statement is in the form
	// subaction name = exp
	auto varDecl = emitVarDecl(
			rewiter, builder, *this, yield.getArguments().front().getType());
	// reset the yield because emitting the var decl may have changed it
	yield = mlir::cast<mlir::rlc::Yield>(getBody().front().getTerminator());

	rewiter.setInsertionPoint(*this);
	auto subActionInfo = rewiter.create<mlir::rlc::SubActionInfo>(
			getLoc(),
			rewiter.getTypeArrayAttr(yield.getArguments().getTypes()),
			getRunOnce(),
			varDecl != nullptr);
	mlir::IRMapping mapping;
	getBody().cloneInto(&subActionInfo.getArguments(), mapping);
	getForwardedArgs().cloneInto(&subActionInfo.getForwardedArgs(), mapping);
	mlir::Block *expansionBlock = rewiter.createBlock(&subActionInfo.getBody());
	rewiter.setInsertionPointToEnd(expansionBlock);

	// if the subaction has *, emit a while loop that will execute
	// subactions until conclusion
	if (not getRunOnce())
	{
		auto loop = rewiter.create<mlir::rlc::WhileStatement>(getLoc());
		rewiter.createBlock(&loop.getCondition());

		mlir::Value result;
		for (mlir::Value frame : yield.getArguments())
		{
			auto isDone = rewiter.create<mlir::rlc::IsDoneOp>(

					getLoc(),
					make_frame_access(
							*this, frame, rewiter, decayCtxFrmType(frame.getType())));
			if (result == nullptr)
				result = isDone;

			result = rewiter.create<mlir::rlc::AndOp>(getLoc(), result, isDone);
		}

		auto isNotDone = rewiter.create<mlir::rlc::NotOp>(getLoc(), result);

		rewiter.create<mlir::rlc::Yield>(getLoc(), mlir::ValueRange({ isNotDone }));

		rewiter.createBlock(&loop.getBody());

		auto finalYield = rewiter.create<mlir::rlc::Yield>(getLoc());
		rewiter.setInsertionPoint(finalYield);
	}

	if (emitSubActionsInvocations(
					builder, rewiter, parent, yield.getArguments(), *this, getLoc())
					.failed())
		return mlir::failure();
	rewiter.setInsertionPointAfter(*this);
	erase();

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::EnumUse::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ExpressionStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	for (auto *op : ops(getBody()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	return mlir::success();
}

static bool expressionIsReference(mlir::Value val)
{
	if (val.getDefiningOp<mlir::rlc::MemberAccess>())
		return true;

	if (val.getDefiningOp<mlir::rlc::ArrayAccess>())
		return true;

	if (val.getDefiningOp<mlir::rlc::DeclarationStatement>())
		return true;

	if (val.getDefiningOp<mlir::rlc::ConstantGlobalOp>())
		return true;

	if (val.getDefiningOp<mlir::rlc::ActionStatement>())
		return true;

	// true if it is a function argument
	if (val.getDefiningOp() == nullptr)
		return true;

	// `if x is T` names again the same x, with the type T
	if (auto casted = val.getDefiningOp<mlir::rlc::ValueUpcastOp>())
		return expressionIsReference(casted.getInput());

	if (auto casted = val.getDefiningOp<mlir::rlc::StorageCast>())
		return expressionIsReference(casted.getOperand());

	if (auto casted = val.getDefiningOp<mlir::rlc::CallOp>())
	{
		auto resultsType =
				mlir::cast<mlir::FunctionType>(casted.getCallee().getType())
						.getResults();
		if (resultsType.empty() or mlir::isa<mlir::rlc::VoidType>(resultsType[0]))
			return false;

		return mlir::isa<mlir::rlc::ReferenceType>(resultsType[0]);
	}
	return false;
}

bool mlir::rlc::DeclarationStatement::isReference()
{
	auto initializer = getBody().front().getTerminator()->getOperand(0);
	return expressionIsReference(initializer);
}

mlir::LogicalResult mlir::rlc::DeclarationStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto &rewriter = builder.getRewriter();
	if (builder.getSymbolTable().outermostTableContains(getSymName()))
	{
		return mlir::rlc::logError(
				getOperation(), "Redeclaration of variable " + getSymName().str());
	}
	for (auto *child : ops(getBody()))
	{
		if (mlir::rlc::typeCheck(*child, builder).failed())
			return mlir::failure();
	}

	rewriter.setInsertionPoint(getOperation());
	auto deducedType = getBody().front().getTerminator()->getOperand(0).getType();

	if (mlir::isa<mlir::rlc::ReferenceType>(getType()) and
			getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
		return mlir::rlc::logError(
				getOperation(),
				"compile time functions cannot declare references, use let");
	if (mlir::isa<mlir::rlc::ReferenceType>(getType()))
	{
		if (not isReference())
		{
			return mlir::rlc::logError(
					getOperation(),
					"Declaration statement is a reference but right hand side of "
					"assigment is not.");
		}
	}
	else
	{
		// compile time functions copy values when they are evaluated
		if (isReference() and
				not getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
		{
			auto yield =
					mlir::dyn_cast<mlir::rlc::Yield>(getBody().front().getTerminator());
			rewriter.setInsertionPoint(yield);
			auto construct = rewriter.create<mlir::rlc::ConstructOp>(
					getLoc(), yield.getArguments()[0].getType());
			rewriter.create<mlir::rlc::ImplicitAssignOp>(
					getLoc(), construct, yield.getArguments()[0]);
			yield->setOperand(0, construct);
			rewriter.setInsertionPoint(*this);
		}

		if (mlir::isa<mlir::rlc::FrameType>(getType()))
		{
			if (getOperation()->getParentOfType<mlir::rlc::FunctionOp>())
			{
				return mlir::rlc::logError(
						getOperation(),
						"Frame variables are only allowed in action functions.");
			}
			deducedType = mlir::rlc::FrameType::get(deducedType);
		}
	}

	if (getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
	{
		// like the parameters of compile time functions, locals holding a type
		// or an Int can be used in type positions, as in return F or T[n]
		if (mlir::rlc::isCompileTimeTypeValue(
						getBody().front().getTerminator()->getOperand(0)))
		{
			deducedType = mlir::rlc::TemplateParameterType::get(
					getContext(), getSymName(), nullptr, mlir::Type());
			builder.getConverter().registerType(getSymName(), deducedType);
		}
		else if (
				mlir::rlc::isCompileTimeList(deducedType) &&
				mlir::isa<mlir::rlc::TypeType>(
						mlir::cast<mlir::rlc::ArrayType>(deducedType).getUnderlying()))
			builder.getConverter().registerType(
					getSymName(),
					mlir::rlc::TemplateParameterType::get(
							getContext(), getSymName(), nullptr, mlir::Type(), true));
		else if (
				auto integer = mlir::dyn_cast<mlir::rlc::IntegerType>(deducedType);
				integer and integer.getSize() == 64)
			builder.getConverter().registerType(
					getSymName(),
					mlir::rlc::TemplateParameterType::get(
							getContext(), getSymName(), nullptr, mlir::rlc::IntegerType::getInt64(getContext())));
	}

	auto newOne = rewriter.create<mlir::rlc::DeclarationStatement>(
			getLoc(), deducedType, getSymName());
	// such as the comment at the end of the line
	newOne->setDiscardableAttrs(getOperation()->getDiscardableAttrDictionary());
	newOne.getBody().takeBody(getBody());
	rewriter.replaceOp(*this, newOne);

	builder.getSymbolTable().add(newOne.getSymName(), newOne);
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ArrayAccess::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (not mlir::isa<mlir::rlc::ArrayType>(getValue().getType()) and
			not mlir::isa<mlir::rlc::OwningPtrType>(getValue().getType()) and
			not mlir::isa<mlir::rlc::StringLiteralType>(getValue().getType()))
	{
		auto newCall =
				builder.emitCall(*this, true, "get", { getValue(), getMemberIndex() });
		if (!newCall)
			return mlir::failure();
		replaceAllUsesWith(newCall);
		newCall->setAttr(
				"array_access_syntax", builder.getRewriter().getUnitAttr());
		erase();
		return mlir::success();
	}

	if (not mlir::isa<mlir::rlc::IntegerType>(getMemberIndex().getType()))
	{
		return mlir::rlc::logError(
				getOperation(), "Array access must have a integer index operand.");
	}

	builder.getRewriter().replaceOpWithNewOp<mlir::rlc::ArrayAccess>(
			*this, getValue(), getMemberIndex());
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::Yield::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

static bool isReturnTypeCompatible(
		mlir::Type returnValue, mlir::Type functionReturnType)
{
	if (auto casted =
					mlir::dyn_cast<mlir::rlc::ReferenceType>(functionReturnType))
		return casted.getUnderlying() == returnValue;

	return returnValue == functionReturnType;
}

mlir::LogicalResult mlir::rlc::ReturnStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto &rewriter = builder.getRewriter();
	for (auto *op : ops(getBody()))
	{
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();
	}
	rewriter.setInsertionPoint(*this);
	auto yield =
			mlir::dyn_cast<mlir::rlc::Yield>(getBody().front().getTerminator());

	assert(yield);
	const bool returnsValue = yield->getNumOperands() != 0;

	auto returnedType = returnsValue ? yield->getOpOperand(0).get().getType()
																	 : mlir::rlc::VoidType::get(getContext());

	setResult(returnedType);

	if (getOperation()->getBlock()->getTerminator() != getOperation())
	{
		return mlir::rlc::logError(
				*this,
				"Return statement should be the last statement of its code block.");
	}

	if (auto parentFunction =
					getOperation()->getParentOfType<mlir::rlc::FunctionOp>())
	{
		mlir::Type returnType =
				(parentFunction.getType().getNumResults() != 0
						 ? parentFunction.getResultTypes()[0]
						 : mlir::rlc::VoidType::get(getContext()));

		if (not isReturnTypeCompatible(getResult(), returnType))
		{
			auto _ = mlir::rlc::logError(
					*this,
					"Return statement returns values incompatible with the function "
					"signature");
			_ = mlir::rlc::logRemark(
					*this, "Return value type is " + prettyType(getResult()));

			return mlir::rlc::logRemark(
					parentFunction,
					"Function return type is " +
							prettyType(parentFunction.getResultTypes()[0]));
		}

		// if we are returning something, and the thing we are returning is a
		// reference, and our parent function returns a non reference type, then
		// make a copy of the returned value
		if (not yield.getArguments().empty() and
				expressionIsReference(yield.getArguments()[0]) and
				not mlir::isa<mlir::rlc::ReferenceType>(returnType))
		{
			rewriter.setInsertionPoint(yield);

			auto construct = rewriter.create<mlir::rlc::ConstructOp>(
					yield.getLoc(), yield.getArguments()[0].getType());
			rewriter.create<mlir::rlc::ImplicitAssignOp>(
					yield.getLoc(), construct, yield.getArguments()[0]);
			yield->setOperand(0, construct);
		}
	}

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::UnresolvedReference::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	bool usedByCall = llvm::any_of(
			getResult().getUsers(), [&](const mlir::OpOperand &operand) -> bool {
				auto call = mlir::dyn_cast<mlir::rlc::CallOp>(*operand.getOwner());
				return call and call.getCallee() == getResult();
			});
	if (usedByCall)
	{
		assert(llvm::count_if(getResult().getUsers(), [](const auto &) {
						 return true;
					 }) == 1);

		return mlir::success();
	}
	auto candidates = builder.getSymbolTable().get(getName());

	if (candidates.empty())
	{
		// a type name passed to a compile time function, as in is_number(Int)
		if (auto typeArgument =
						mlir::rlc::resolveCompileTimeTypeArgument(*this, builder))
		{
			replaceAllUsesWith(typeArgument.getResult());
			builder.getRewriter().eraseOp(*this);
			return typeArgument.typeCheck(builder);
		}
		if (mlir::rlc::emitErrorIfDeferred(*this, getName()))
			return mlir::failure();
		return logError(*this, "No known value " + getName());
	}

	if (auto casted =
					mlir::dyn_cast<mlir::rlc::FrameType>(candidates.front().getType()))
	{
		auto newValue = builder.getRewriter().create<mlir::rlc::StorageCast>(
				getLoc(), casted.getUnderlying(), candidates.front());
		replaceAllUsesWith(newValue.getResult());
	}
	else if (
			auto casted =
					mlir::dyn_cast<mlir::rlc::ContextType>(candidates.front().getType()))
	{
		auto newValue = builder.getRewriter().create<mlir::rlc::StorageCast>(
				getLoc(), casted.getUnderlying(), candidates.front());
		replaceAllUsesWith(newValue.getResult());
	}
	else
	{
		replaceAllUsesWith(candidates.front());
	}

	builder.getRewriter().eraseOp(*this);
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::Constant::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ValueUpcastOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::UncheckedIsOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto &rewriter = builder.getRewriter();
	builder.getConverter().setErrorLocation(getLoc());
	auto deducedType = builder.getConverter().convertType(getTypeOrTrait());
	// converted only when the type is valid, not to report its errors twice
	auto shugarizedType =
			deducedType ? builder.getConverter().shugarizedConvertType(getTypeOrTrait()) : mlir::Type();
	if (deducedType == nullptr)
	{
		return mlir::rlc::logRemark(*this, "In Is expression");
	}

	rewriter.setInsertionPoint(getOperation());
	rewriter.replaceOpWithNewOp<mlir::rlc::IsOp>(
			*this,
			getExpression(),
			deducedType,
			getShugarizedType().replaceType(shugarizedType));

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::UsingTypeOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	{
		auto _ = builder.addSymbolTable();

		for (auto *op : ops(getBody()))
			if (mlir::rlc::typeCheck(*op, builder).failed())
				return mlir::failure();
	}

	auto underlyingType =
			mlir::dyn_cast<mlir::rlc::Yield>(getBody().back().getTerminator())
					.getArguments()[0]
					.getType();
	builder.getConverter().registerType(
			getName(), mlir::rlc::AliasType::get(getName(), underlyingType));

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::StatementList::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto _ = builder.addSymbolTable();

	for (auto *op : ops(getBody()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::UncheckedTraitDefinition::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto &rewriter = builder.getRewriter();
	auto _ = builder.addSymbolTable();
	auto parameters = convertTemplateParameters(builder.getConverter());
	if (mlir::failed(parameters))
		return mlir::failure();

	llvm::SmallVector<mlir::rlc::FunctionOp, 4> Ops(
			getBody().getOps<mlir::rlc::FunctionOp>());
	for (auto op : Ops)
		if (op.typeCheckFunctionDeclaration(rewriter, builder.getConverter())
						.failed())
			return mlir::failure();

	llvm::SmallVector<mlir::StringAttr> names;
	llvm::SmallVector<mlir::FunctionType> types;
	llvm::SmallVector<mlir::ArrayAttr> argNames;

	for (auto op : getBody().getOps<mlir::rlc::FunctionOp>())
	{
		names.push_back(op.getUnmangledNameAttr());
		types.push_back(op.getFunctionType());
		argNames.push_back(rewriter.getStrArrayAttr(op.getArgNames()));
	}

	llvm::SmallVector<mlir::Type> typeNames;
	for (auto t : *parameters)
	{
		typeNames.push_back(
				TemplateParameterType::get(
						getContext(),
						("TraitType" + t.getName()).str(),
						nullptr,
						t.getValueType()));
	}

	auto type = mlir::rlc::TraitMetaType::get(
			getContext(), getName(), typeNames, types, names, argNames);
	rewriter.setInsertionPointAfter(*this);
	auto op = rewriter.create<mlir::rlc::TraitDefinition>(getLoc(), type);
	// kept for the formatter and the language server
	op->setAttr(
			"template_type_ranges", (*this)->getAttr("template_type_ranges"));
	llvm::SmallVector<mlir::Attribute> functionParameters;
	for (auto fun : getBody().getOps<mlir::rlc::FunctionOp>())
		functionParameters.push_back(fun.getTemplateParameters());
	op->setAttr("function_parameters", rewriter.getArrayAttr(functionParameters));

	// replace the template parameters provided by the user with one prefixed
	// with TraitType so that it does not clashes with regular names
	mlir::rlc::TypeSubstitution renaming;
	for (auto templateParameter : *parameters)
		renaming.add(
				templateParameter,
				mlir::rlc::TemplateParameterType::get(
						op.getContext(),
						("TraitType" + templateParameter.getName()).str(),
						templateParameter.getTrait(),
						templateParameter.getValueType()));
	renaming.applyTo(op, /*nested=*/false);
	rewriter.eraseOp(*this);
	return mlir::success();
}

static void promoteArgumentOfIsOp(
		mlir::rlc::ModuleBuilder &builder, mlir::rlc::IfStatement op)
{
	auto &rewriter = builder.getRewriter();
	auto &table = builder.getSymbolTable();
	auto isOp = op.getCondition()
									.front()
									.getTerminator()
									->getOperand(0)
									.getDefiningOp<mlir::rlc::IsOp>();
	if (not isOp)
		return;

	rewriter.setInsertionPointToStart(&op.getTrueBranch().front());
	if (auto trait =
					mlir::dyn_cast<mlir::rlc::TraitMetaType>(isOp.getTypeOrTrait()))
	{
		for (size_t index : ::rlc::irange(trait.getRequestedFunctionTypes().size()))
		{
			auto methodType = mlir::cast<mlir::FunctionType>(
					trait.getRequestedFunctionTypes()[index]);
			auto instantiated = replaceTemplateParameter(
					methodType,
					mlir::cast<mlir::rlc::TemplateParameterType>(
							trait.getTemplateParameters().back()),
					isOp.getExpression().getType());
			auto upcastedValue = rewriter.create<mlir::rlc::TemplateInstantiationOp>(
					isOp.getLoc(),
					instantiated,
					builder.getTraitDefinition(trait).getResults()[index]);

			llvm::StringRef methodName = trait.getRequestedFunctionNames()[index];
			table.add(methodName, upcastedValue);
		}
		return;
	}

	mlir::Value isOperand = isOp.getExpression();
	llvm::StringRef name = table.lookUpValue(isOperand);
	if (auto casted = mlir::dyn_cast_or_null<mlir::rlc::StorageCast>(
					isOperand.getDefiningOp()))
	{
		name = table.lookUpValue(casted.getOperand());
		mlir::IRMapping mapping;
		isOperand =
				rewriter.clone(*isOperand.getDefiningOp(), mapping)->getResult(0);
	}

	if (name.empty())
		return;

	auto upcastedValue = rewriter.create<mlir::rlc::ValueUpcastOp>(
			isOp.getLoc(), isOp.getTypeOrTrait(), isOperand);
	table.add(name, upcastedValue);
}

mlir::LogicalResult mlir::rlc::StorageCast::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::TemplateInstantiationOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ShortCircuitingOr::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto &rewriter = builder.getRewriter();
	for (auto *op : ops(getLhs()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	auto yield =
			mlir::cast<mlir::rlc::Yield>(getLhs().getBlocks().back().getTerminator());

	if (yield.getArguments().size() != 1 or
			!mlir::isa<mlir::rlc::BoolType>(yield.getArguments().front().getType()))
	{
		auto op = yield.getArguments().front().getDefiningOp();
		return logError(getOperation(), "Left hand operand of or must be Bool");
	}

	for (auto *op : ops(getRhs()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	yield =
			mlir::cast<mlir::rlc::Yield>(getRhs().getBlocks().back().getTerminator());

	if (yield.getArguments().size() != 1 or
			!mlir::isa<mlir::rlc::BoolType>(yield.getArguments().front().getType()))
	{
		auto op = yield.getArguments().front().getDefiningOp();
		return logError(getOperation(), "Right hand operand of or must be Bool");
	}

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ShortCircuitingAnd::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto &rewriter = builder.getRewriter();
	for (auto *op : ops(getLhs()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	auto yield =
			mlir::cast<mlir::rlc::Yield>(getLhs().getBlocks().back().getTerminator());

	if (yield.getArguments().size() != 1 or
			!mlir::isa<mlir::rlc::BoolType>(yield.getArguments().front().getType()))
	{
		auto op = yield.getArguments().front().getDefiningOp();
		return logError(getOperation(), "Left hand operand of and must be Bool");
	}

	for (auto *op : ops(getRhs()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	yield =
			mlir::cast<mlir::rlc::Yield>(getRhs().getBlocks().back().getTerminator());

	if (yield.getArguments().size() != 1 or
			!mlir::isa<mlir::rlc::BoolType>(yield.getArguments().front().getType()))
	{
		auto op = yield.getArguments().front().getDefiningOp();
		return logError(getOperation(), "Right hand operand of and must be Bool");
	}

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::IfStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto &rewriter = builder.getRewriter();
	for (auto *op : ops(getCondition()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	if (not mlir::isa<mlir::rlc::BoolType>(
					getCondition().front().getTerminator()->getOperand(0).getType()))
	{
		return logError(*this, "If statement condition type must be Bool");
		return mlir::failure();
	}

	{
		auto _ = builder.addSymbolTable();
		promoteArgumentOfIsOp(builder, *this);
		for (auto *op : ops(getTrueBranch()))
			if (mlir::rlc::typeCheck(*op, builder).failed())
				return mlir::failure();
	}

	{
		auto _ = builder.addSymbolTable();
		for (auto *op : ops(getElseBranch()))
			if (mlir::rlc::typeCheck(*op, builder).failed())
				return mlir::failure();
	}

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ArrayCallOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	assert(
			(getNumResults() == 0 or
			 not mlir::isa<mlir::rlc::UnknownType>(getResult(0).getType())) and
			"unuspported, array calls should be only emitted with a correct type "
			"already");
	return mlir::success();
}

// The callee of F(args), where F is a Function template parameter. Which
// function it is, and what it returns, is known once the template is
// instantiated. Until then the call returns function_result(F).
static mlir::Value functionParameterCallee(
		mlir::rlc::ModuleBuilder &builder, mlir::rlc::CallOp call)
{
	auto reference =
			call.getCallee().getDefiningOp<mlir::rlc::UnresolvedReference>();
	if (not reference or call.getIsMemberCall() or
			call->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
		return nullptr;
	auto type = builder.getConverter().getTypes().getOne(reference.getName());
	auto parameter =
			mlir::dyn_cast_or_null<mlir::rlc::TemplateParameterType>(type);
	if (not parameter or not parameter.isValueParameter() or
			not mlir::isa<mlir::FunctionType>(parameter.getValueType()))
		return nullptr;

	auto result = mlir::rlc::TypeCallType::get(
			call.getContext(), "function_result", { parameter }, nullptr);
	builder.getRewriter().setInsertionPoint(call);
	return builder.getRewriter().create<mlir::rlc::ValueLiteralUse>(
			reference.getLoc(),
			mlir::FunctionType::get(
					call.getContext(), call.getArgs().getTypes(), { result }),
			parameter);
}

// The template arguments of a valid call, as the formatter and the language
// server need them.
static mlir::ArrayAttr checkedTemplateArguments(
		mlir::rlc::ModuleBuilder &builder,
		mlir::Value callee,
		llvm::ArrayRef<mlir::rlc::ShugarizedTypeAttr> written)
{
	if (auto instance = callee.getDefiningOp<mlir::rlc::TemplateInstantiationOp>())
		callee = instance.getInputTemplate();
	auto checked = builder.getConverter().convertFunctionArguments(
			mlir::rlc::OverloadResolver::writableParameters(callee), written);
	assert(mlir::succeeded(checked) && "the arguments of a valid call are valid");
	llvm::SmallVector<mlir::Attribute> result;
	for (auto [argument, type] : llvm::zip(written, *checked))
		result.push_back(argument.replaceType(type));
	return builder.getRewriter().getArrayAttr(result);
}

static llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2> writtenArguments(
		std::optional<mlir::ArrayAttr> arguments)
{
	if (not arguments)
		return {};
	return llvm::to_vector<2>(
			arguments->getAsRange<mlir::rlc::ShugarizedTypeAttr>());
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::CallOp::getShugarizedTypes()
{
	return writtenArguments(getWrittenTemplateArguments());
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::UnresolvedReference::getShugarizedTypes()
{
	return writtenArguments(getWrittenTemplateArguments());
}

mlir::LogicalResult mlir::rlc::CallOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto &rewriter = builder.getRewriter();

	mlir::Operation *newCall = nullptr;
	auto unresolvedCallee =
			getCallee().getDefiningOp<mlir::rlc::UnresolvedReference>();
	llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr> templateArguments;
	if (unresolvedCallee)
		templateArguments = unresolvedCallee.getShugarizedTypes();
	if (auto callee = functionParameterCallee(builder, *this))
	{
		if (not templateArguments.empty())
			return logError(
					*this,
					unresolvedCallee.getName() +
							" is a function, it takes no template arguments");
		rewriter.setInsertionPoint(getOperation());
		auto call =
				rewriter.create<mlir::rlc::CallOp>(getLoc(), callee, false, getArgs());
		if (getOperation()->hasAttr("post_fix_call"))
			call->setAttr("post_fix_call", rewriter.getUnitAttr());
		rewriter.replaceOp(*this, call.getResults());
		rewriter.eraseOp(unresolvedCallee);
		return mlir::success();
	}
	if (isCallToCompileTimeFunction(*this))
	{
		if (not templateArguments.empty())
			return logError(
					*this,
					unresolvedCallee.getName() +
							" is a compile time function, it receives types as arguments, "
							"as in " +
							unresolvedCallee.getName() + "(Int)");
		rewriter.setInsertionPoint(getOperation());
		auto call = rewriter.create<mlir::rlc::CompileTimeCallOp>(
				getLoc(),
				mlir::rlc::UnknownType::get(getContext()),
				unresolvedCallee.getName(),
				getArgs(),
				nullptr);
		rewriter.replaceOp(getOperation(), call.getResult());
		if (unresolvedCallee.getResult().use_empty())
			rewriter.eraseOp(unresolvedCallee);
		return call.typeCheck(builder);
	}
	// ordinary functions are type checked after compile time functions, and
	// cannot be evaluated by the compiler
	if (unresolvedCallee and
			getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
		return logError(
				*this,
				unresolvedCallee.getName() +
						" is not a compile time function, compile time functions can "
						"only call compile time functions");
	if (unresolvedCallee)
	{
		rewriter.setInsertionPoint(getOperation());
		newCall = builder.emitCall(
				unresolvedCallee,
				getIsMemberCall(),
				unresolvedCallee.getName(),
				getArgs(),
				/*log=*/true,
				/*allowImplicitAssigns=*/true,
				templateArguments);
		if (newCall == nullptr)
			return mlir::failure();
		if (not templateArguments.empty())
		{
			auto call = mlir::cast<mlir::rlc::CallOp>(newCall);
			call.setWrittenTemplateArgumentsAttr(checkedTemplateArguments(
					builder, call.getCallee(), templateArguments));
			// round<Draft>(x) calls draft_round
			if (call.getCallee().getDefiningOp<mlir::rlc::ActionFunction>())
				call->setAttr(writtenCalleeAttr, unresolvedCallee.getNameAttr());
		}
	}
	else
	{
		if (not mlir::isa<mlir::FunctionType>(getCallee().getType()))
		{
			return logError(*this, "Cannot call non function type");
		}

		newCall = rewriter.create<mlir::rlc::CallOp>(
				getLoc(), getCallee(), getIsMemberCall(), getArgs());
	}
	if (getOperation()->hasAttr("post_fix_call"))
		newCall->setAttr("post_fix_call", rewriter.getUnitAttr());

	if (newCall->getNumResults() != 0)
	{
		rewriter.replaceOp(*this, newCall->getResults());
		if (unresolvedCallee)
			rewriter.eraseOp(unresolvedCallee);

		return checkActionOf(builder, newCall->getResults()[0].getType());
	}

	if (newCall->getNumResults() == 0 and not getResults().empty() and
			not getResults().front().getUsers().empty())
	{
		return logError(
				*this, "Call of void returning function cannot be used as expression");
	}

	rewriter.eraseOp(*this);
	if (unresolvedCallee)
		rewriter.eraseOp(unresolvedCallee);
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::CanOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto &rewriter = builder.getRewriter();
	rewriter.replaceOpWithNewOp<CanOp>(*this, getCallee());
	return mlir::success();
}

bool mlir::rlc::ForFieldStatement::hasFieldNameVariable()
{
	auto yield = mlir::cast<mlir::rlc::Yield>(
			getCondition().getBlocks().back().getTerminator());
	return yield.getArguments().size() + 1 == getNames().size();
}

mlir::LogicalResult mlir::rlc::ForFieldStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto &rewriter = builder.getRewriter();
	for (auto *op : ops(getCondition()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	auto yield = mlir::cast<mlir::rlc::Yield>(
			getCondition().getBlocks().back().getTerminator());
	if (yield.getArguments().size() != getNames().size() and
			not hasFieldNameVariable())
	{
		return logError(
				*this,
				"Missmatched count between for induction variables and for "
				"arguments. The number of induction varaibles must be exactly the "
				"same "
				"as the number of expressions, or one more to capture the name of "
				"the "
				"field");
	}

	for (auto argument : yield.getArguments())
	{
		if (argument.getType() != yield.getArguments()[0].getType())
		{
			if (isTemplateType(argument.getType()).succeeded() ||
					isTemplateType(yield.getArguments()[0].getType()).succeeded())
				continue;
			auto first = mlir::dyn_cast<ClassType>(yield.getArguments()[0].getType());
			auto other = mlir::dyn_cast<ClassType>(argument.getType());
			if (!first || !other || first.getMembers().size() != other.getMembers().size())
				return logError(*this, "parallel field iteration requires classes with equal field counts");
		}
	}

	auto _ = builder.addSymbolTable();
	if (hasFieldNameVariable())
	{
		auto fieldName = mlir::cast<mlir::StringAttr>(*getNames().begin());
		getBody().front().getArguments()[0].setType(
				mlir::rlc::StringLiteralType::get(getContext()));
		builder.getSymbolTable().add(fieldName, getBody().getArgument(0));
	}
	for (auto [argument, name] :
			 llvm::zip(getNonFieldNameArgs(), getNonFieldNameNames()))
		builder.getSymbolTable().add(mlir::cast<mlir::StringAttr>(name), argument);

	for (auto *op : ops(getBody()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ActionsStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (getOperation()->getParentOfType<mlir::rlc::FunctionOp>())
		return mlir::rlc::logError(
				*this, "Actions statements can only appear in Action Functions");
	auto &rewriter = builder.getRewriter();

	for (auto &region : getActions())
	{
		// the program stops at it, and it is what tells the options apart
		auto written = llvm::find_if(region.getOps(), [](mlir::Operation &op) {
			return not mlir::isa<mlir::rlc::Comment>(op);
		});
		if (written == region.op_end() or
				not mlir::isa<mlir::rlc::ActionStatement>(*written))
			return logError(
					written == region.op_end() ? getOperation() : &*written,
					"each option of an actions statement must start with an act");

		auto _ = builder.addSymbolTable();
		for (auto *op : ops(region))
			if (mlir::rlc::typeCheck(*op, builder).failed())
				return mlir::failure();
	}

	if (getActions().empty())
	{
		return logError(
				*this, "Actions statement must have at least 1 sub action statement");
	}

	return mlir::success();
}

static mlir::LogicalResult checkHasNoActions(mlir::rlc::ForLoopStatement loop)
{
	bool foundOne = false;
	loop.walk([&](mlir::rlc::ActionStatement statement) { foundOne = true; });
	if (not foundOne)
		return mlir::success();
	return logError(
			loop,
			"At the moment actions inside for loops are not allowed, rewrite it as "
			"a while loop. In the future they will be supported");
}

mlir::LogicalResult mlir::rlc::ForLoopStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (checkHasNoActions(*this).failed())
		return mlir::failure();

	for (auto *op : ops(getRangeExpression()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	// compile time functions iterate over the lists returned by reflection
	// builtins, the body is evaluated once for each element
	if (getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
	{
		auto range = mlir::cast<mlir::rlc::Yield>(
										 getRangeExpression().front().getTerminator())
										 .getArguments()[0];
		if (mlir::rlc::isCompileTimeTypeValue(range))
			return logError(
					*this,
					"compile time functions can only iterate over lists, but this is "
					"a type, iterate over field_types or alternative_types instead");
		if (not mlir::rlc::isCompileTimeList(range.getType()))
			return logError(
					*this,
					"compile time functions can only iterate over lists, such as "
					"field_types(T), but this is " +
							mlir::rlc::withArticle(prettyType(range.getType())));
		auto _ = builder.addSymbolTable();
		for (auto *op : ops(getBody()))
			if (mlir::rlc::typeCheck(*op, builder).failed())
				return mlir::failure();
		return mlir::success();
	}

	auto &rewriter = builder.getRewriter();

	mlir::rlc::OverloadResolver resolver(builder.getSymbolTable(), nullptr);

	auto yield = mlir::cast<mlir::rlc::Yield>(
			getRangeExpression().front().getTerminator());
	auto inductionVarType = yield.getArguments()[0].getType();

	auto maybeSizeFunction =
			resolver.findOverload(getLoc(), true, "size", { inductionVarType });
	if (!maybeSizeFunction or
			mlir::cast<mlir::FunctionType>(maybeSizeFunction.getType())
							.getResult(0) != mlir::rlc::IntegerType::getInt64(getContext()))
	{
		return logError(
				*this,
				"For loop argument expression of type " + prettyType(inductionVarType) +
						" has no method size() -> Int");
	}

	auto maybeGetFunction = resolver.findOverload(
			getLoc(),
			true,
			"get",
			{ inductionVarType, mlir::rlc::IntegerType::getInt64(getContext()) });
	if (!maybeGetFunction or
			mlir::cast<mlir::FunctionType>(maybeGetFunction.getType()).getResult(0) ==
					mlir::rlc::VoidType::get(getContext()))
	{
		return logError(
				*this,
				"For loop argument expression of type " + prettyType(inductionVarType) +
						" has no method get(Int index) that returns a non void type");
	}

	auto _ = builder.addSymbolTable();
	for (auto *op : ops(getBody()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	// the subactions are replaced with their actions when they are checked
	return checkHasNoActions(*this);
}

mlir::LogicalResult mlir::rlc::ForLoopVarDeclOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	builder.getRewriter().setInsertionPointAfter(*this);
	mlir::rlc::OverloadResolver resolver(builder.getSymbolTable(), nullptr);
	auto parent = getOperation()->getParentOfType<mlir::rlc::ForLoopStatement>();
	if (not parent)
		return logError(*this, "for loop var decl found outside of for loop");

	auto yield = mlir::cast<mlir::rlc::Yield>(
			parent.getRangeExpression().front().getTerminator());
	auto inductionVarType = yield.getArguments()[0].getType();

	// in compile time functions the variable holds an element of a list.
	// Like locals, variables holding a type can be used in type positions
	if (getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
	{
		auto element =
				mlir::cast<mlir::rlc::ArrayType>(inductionVarType).getUnderlying();
		if (mlir::isa<mlir::rlc::TypeType>(element))
		{
			element = mlir::rlc::TemplateParameterType::get(
					getContext(), getName(), nullptr, mlir::Type());
			builder.getConverter().registerType(getName(), element);
		}
		getResult().setType(element);
		builder.getSymbolTable().add(getName(), getResult());
		return mlir::success();
	}

	auto maybeGetFunction = resolver.instantiateOverload(
			builder.getRewriter(),
			true,
			getLoc(),
			"get",
			{ inductionVarType, mlir::rlc::IntegerType::getInt64(getContext()) });
	auto type = mlir::cast<mlir::FunctionType>(maybeGetFunction.getType())
									.getResults()[0];
	if (auto casted = mlir::dyn_cast<mlir::rlc::ReferenceType>(type))
		type = casted.getUnderlying();

	getResult().setType(type);
	mlir::Value value = getResult();

	builder.getSymbolTable().add(getName(), value);
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::WhileStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto &rewriter = builder.getRewriter();
	for (auto *op : ops(getCondition()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	if (not mlir::isa<mlir::rlc::BoolType>(
					getCondition().front().getTerminator()->getOperand(0).getType()))
	{
		return logError(*this, "While loop condition is not boolean");
	}

	auto _ = builder.addSymbolTable();
	for (auto *op : ops(getBody()))
		if (mlir::rlc::typeCheck(*op, builder).failed())
			return mlir::failure();

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ConstantGlobalOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	builder.getConverter().setErrorLocation(getLoc());
	auto deducedType = builder.getConverter().convertType(getType());
	// converted only when the type is valid, not to report its errors twice
	auto shugarizedType =
			deducedType ? builder.getConverter().shugarizedConvertType(getType()) : mlir::Type();
	if (deducedType == nullptr or shugarizedType == nullptr)
	{
		return mlir::failure();
	}

	getResult().setType(deducedType);
	setShugarizedTypeAttr(getShugarizedType()->replaceType(shugarizedType));
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ConstructOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	builder.getConverter().setErrorLocation(getLoc());
	auto deducedType = builder.getConverter().convertType(getType());
	// converted only when the type is valid, not to report its errors twice
	auto shugarizedType =
			deducedType ? builder.getConverter().shugarizedConvertType(getType()) : mlir::Type();
	if (deducedType == nullptr or shugarizedType == nullptr)
	{
		return mlir::failure();
	}

	if (hasUnexpandedPack(deducedType))
		return logError(
				*this, "a type pack cannot be constructed as a single value");
	getResult().setType(deducedType);
	setShugarizedTypeAttr(getShugarizedType()->replaceType(shugarizedType));
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::CastOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ConditionOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (mlir::isa<mlir::rlc::BoolType>(getValidator().getType()))
	{
		builder.getRewriter().replaceOp(*this, getValidator());
		return mlir::success();
	}
	if (not getOperation()->getParentOfType<ActionStatement>())
		return logError(
				*this,
				"A condition of a function must be a Bool, not " +
						prettyType(getValidator().getType()));
	// it waits for defineValidators, since is_valid can use the frame of an
	// action, whose fields are known when its whole body is type checked
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ActionStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto parent = getOperation()->getParentOfType<mlir::rlc::ActionFunction>();
	if (not parent)
		return mlir::rlc::logError(
				*this, "Action statements can only appear in Action Functions");

	auto &rewriter = builder.getRewriter();
	auto point = rewriter.saveInsertionPoint();

	if (getPrecondition().empty())
	{
		rewriter.createBlock(&getPrecondition());

		auto trueValue =
				builder.getRewriter().create<mlir::rlc::Constant>(getLoc(), true);
		builder.getRewriter().create<mlir::rlc::Yield>(
				getLoc(), mlir::ValueRange({ trueValue }));
	}
	rewriter.restoreInsertionPoint(point);

	llvm::SmallVector<mlir::Type, 4> newResultTypes;
	llvm::SmallVector<mlir::rlc::FunctionArgumentAttr, 4> argInfo;
	unsigned contextArgCounts = 0;
	for (auto arg : llvm::zip(parent.getArgumentTypes(), parent.getArgNames()))
	{
		auto type = std::get<0>(arg);
		if (mlir::isa<mlir::rlc::ContextType>(type))
		{
			getPrecondition().front().insertArgument(
					contextArgCounts++, type, getLoc());
			newResultTypes.push_back(type);
			argInfo.push_back(
					mlir::rlc::FunctionArgumentAttr::get(
							type.getContext(), std::get<1>(arg)));
		}
	}

	for (auto &operand : getPrecondition().front().getArguments())
	{
		builder.getConverter().setErrorLocation(operand.getLoc());
		auto converted = builder.getConverter().convertType(operand.getType());
		if (not converted)
		{
			return logRemark(*this, "in of argument of action statement");
		}
		operand.setType(converted);
	}

	for (auto result : getResults())
	{
		builder.getConverter().setErrorLocation(getLoc());
		auto deduced = builder.getConverter().convertType(result.getType());
		if (deduced == nullptr)
			return mlir::failure();
		result.setType(deduced);
	}

	for (auto result : getResults())
		newResultTypes.push_back(result.getType());

	for (auto arg : getInfo().getArguments())
	{
		auto deduced = builder.getConverter().shugarizedConvertType(
				arg.getShugarizedType().getType());
		argInfo.push_back(arg.replaceType(deduced));
	}

	auto newDecl = builder.getRewriter().create<mlir::rlc::ActionStatement>(
			getLoc(),
			newResultTypes,
			getName(),
			mlir::rlc::FunctionInfoAttr::get(getContext(), argInfo));
	// such as the comment at the end of the line
	newDecl->setDiscardableAttrs(getOperation()->getDiscardableAttrDictionary());

	newDecl.getPrecondition().takeBody(getPrecondition());

	llvm::SmallVector<mlir::Operation *, 4> ToCheck;
	for (auto &ops : newDecl.getPrecondition().getOps())
	{
		ToCheck.push_back(&ops);
	}

	{
		auto _ = builder.addSymbolTable();
		for (auto [name, res] : llvm::zip(
						 newDecl.getDeclaredNames(),
						 newDecl.getPrecondition().getArguments()))
			builder.getSymbolTable().add(name, res);

		for (auto *op : ToCheck)
		{
			if (mlir::rlc::typeCheck(*op, builder).failed())
				return mlir::failure();
		}
	}

	for (auto [name, res] :
			 llvm::zip(newDecl.getDeclaredNames(), newDecl.getResults()))
		builder.getSymbolTable().add(name.str(), res);

	erase();
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::AsByteArrayOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	int64_t size = 0;
	if (mlir::isa<mlir::rlc::BoolType>(getLhs().getType()))
	{
		size = 1;
	}
	else if (mlir::isa<mlir::rlc::FloatType>(getLhs().getType()))
	{
		size = 8;
	}
	else if (
			auto casted = mlir::dyn_cast<mlir::rlc::IntegerType>(getLhs().getType()))
	{
		size = casted.getSize() / 8;
	}
	else
	{
		return logError(*this, "Input of to_byte_array must be a primitive type");
	}

	builder.getRewriter().replaceOpWithNewOp<mlir::rlc::AsByteArrayOp>(
			*this,
			mlir::rlc::ArrayType::get(
					getContext(), mlir::rlc::IntegerType::getInt8(getContext()), size),
			getLhs());
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::FromByteArrayOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (not mlir::isa<mlir::rlc::ArrayType>(getLhs().getType()))
	{
		return logError(
				*this, "Builtin from byte_array_argument must be a byte array");
		return mlir::failure();
	}
	auto castedInput = mlir::cast<mlir::rlc::ArrayType>(getLhs().getType());
	if (castedInput.getUnderlying() !=
			mlir::rlc::IntegerType::getInt8(getContext()))
	{
		return logError(
				*this, "builtin from_byte_array argument must be a byte array");
	}

	builder.getConverter().setErrorLocation(getLoc());
	auto converted = builder.getConverter().convertType(getResult().getType());

	if (not converted)
	{
		return logError(
				*this,
				"Type argument of __builtin_from_array must be a primitive type, "
				"not " +
						prettyType(getResult().getType()));
	}

	if (mlir::isa<mlir::rlc::FloatType>(converted))
	{
		if (castedInput.getArraySize() != 8)
		{
			return logError(
					*this,
					"Builtin from_byte_array to float must have a array of 8 bytes "
					"as input");
		}
		getResult().setType(converted);
		return mlir::success();
	}

	if (mlir::isa<mlir::rlc::BoolType>(converted))
	{
		if (castedInput.getArraySize() != 1)
		{
			return logError(
					*this,
					"Builtin from_byte_array to bool must have a array of 1 bytes "
					"as input");
		}
		getResult().setType(converted);
		return mlir::success();
	}

	if (auto casted = mlir::dyn_cast<mlir::rlc::IntegerType>(converted))
	{
		if (castedInput.getArraySize() != casted.getSize() / 8)
		{
			return logError(
					*this,
					std::string(
							"Builtin from_byte_array to integer must have a array of ") +
							llvm::Twine((casted.getSize() / 8)) +
							std::string(" bytes as input"));
		}
		getResult().setType(converted);
		return mlir::success();
	}
	return logError(
			*this,
			"Cannot convert byte array to desiderated output, only primitive types "
			"are supported");
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::ClassFieldDeclaration::getShugarizedTypes()
{
	llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2> toReturn;

	if (getDeclaration().getShugarizedType() != nullptr)
		toReturn.push_back(getDeclaration().getShugarizedType());
	return toReturn;
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::ConstantGlobalOp::getShugarizedTypes()
{
	if (getShugarizedType().has_value())
		return { *getShugarizedType() };
	return {};
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::ActionFunction::getShugarizedTypes()
{
	llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2> toReturn;

	for (auto parameter : getInfo().getArguments())
		if (parameter.getShugarizedType() != nullptr)
			toReturn.push_back(parameter.getShugarizedType());
	return toReturn;
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::ActionInstance::getShugarizedTypes()
{
	return llvm::to_vector<2>(
			getTemplateArguments().getAsRange<mlir::rlc::ShugarizedTypeAttr>());
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::ActionStatement::getShugarizedTypes()
{
	llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2> toReturn;

	for (auto parameter : getInfo().getArguments())
		if (parameter.getShugarizedType() != nullptr)
			toReturn.push_back(parameter.getShugarizedType());
	return toReturn;
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::FlatFunctionOp::getShugarizedTypes()
{
	llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2> toReturn;

	if (getInfo().getShugarizedReturnType() != nullptr)
		toReturn.push_back(getInfo().getShugarizedReturnType());

	for (auto parameter : getInfo().getArguments())
		if (parameter.getShugarizedType() != nullptr)
			toReturn.push_back(parameter.getShugarizedType());
	return toReturn;
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::FunctionOp::getShugarizedTypes()
{
	llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2> toReturn;

	if (getInfo().getShugarizedReturnType() != nullptr)
		toReturn.push_back(getInfo().getShugarizedReturnType());

	for (auto parameter : getInfo().getArguments())
		if (parameter.getShugarizedType() != nullptr)
			toReturn.push_back(parameter.getShugarizedType());
	return toReturn;
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::IsOp::getShugarizedTypes()
{
	if (not getShugarizedType().has_value())
		return {};
	return { *getShugarizedType() };
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::TypeAliasOp::getShugarizedTypes()
{
	if (getShugarizedType().has_value())
		return { *getShugarizedType() };
	return {};
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::UncheckedIsOp::getShugarizedTypes()
{
	return { getShugarizedType() };
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::FromByteArrayOp::getShugarizedTypes()
{
	return { getShugarizedType() };
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::ConstructOp::getShugarizedTypes()
{
	if (getShugarizedType().has_value())
		return { *getShugarizedType() };
	return {};
}

mlir::LogicalResult mlir::rlc::StringLiteralOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::InitOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	llvm::SmallVector<mlir::Type> acceptable;
	acceptable.push_back(mlir::rlc::IntegerType::getInt64(this->getContext()));
	acceptable.push_back(mlir::rlc::IntegerType::getInt8(this->getContext()));
	acceptable.push_back(mlir::rlc::BoolType::get(this->getContext()));
	acceptable.push_back(mlir::rlc::FloatType::get(this->getContext()));
	return mlir::rlc::detail::typeCheckInteralOp(
			*this, builder, acceptable, mlir::rlc::VoidType::get(this->getContext()));
}

mlir::LogicalResult mlir::rlc::FormatStringOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto _ = builder.addSymbolTable();
	for (auto *child : ops(getBody()))
	{
		if (mlir::rlc::typeCheck(*child, builder).failed())
			return mlir::failure();
	}

	auto yield = mlir::cast<mlir::rlc::Yield>(getBody().front().getTerminator());
	getResult().setType(yield.getArguments()[0].getType());
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::InitializerListOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto yield =
			mlir::dyn_cast<mlir::rlc::Yield>(getBody().back().getTerminator());

	if (yield.getArguments().empty())
		return logError(*this, "Initializer list cannot be empty");

	for (auto *child : ops(getBody()))
	{
		if (mlir::rlc::typeCheck(*child, builder).failed())
			return mlir::failure();
	}

	for (auto element : yield.getArguments())
	{
		if (element.getType() != yield.getArguments()[0].getType())
		{
			auto _ =
					logError(*this, "initializer list has arguments of different type");
			if (element.getDefiningOp() == nullptr)
			{
				return logRemark(
						element.getParentBlock()->getParentOp(),
						"missmatched argument here");
			}
			else
			{
				return logRemark(element.getDefiningOp(), "missmatched argument here");
			}
		}
	}

	auto type = mlir::rlc::ArrayType::get(
			getContext(),
			yield.getArguments()[0].getType(),
			yield.getArguments().size());

	getResult().setType(type);

	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ImplicitAssignOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	builder.getRewriter().replaceOpWithNewOp<mlir::rlc::ImplicitAssignOp>(
			*this, getLhs(), getRhs());
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::MallocOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	builder.getConverter().setErrorLocation(getLoc());
	auto converted = builder.getConverter().convertType(getResult().getType());
	// converted only when the type is valid, not to report its errors twice
	auto shugarized =
			converted ? builder.getConverter().shugarizedConvertType(getShugarizedType().getType()) : mlir::Type();
	if (not converted or not shugarized)
	{
		return mlir::failure();
	}
	setShugarizedTypeAttr(getShugarizedType().replaceType(shugarized));
	getResult().setType(converted);
	return mlir::success();
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::MallocOp::getShugarizedTypes()
{
	return { getShugarizedType() };
}

mlir::LogicalResult mlir::rlc::InplaceInitializeOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::DestroyOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::FreeOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::BuiltinMangledNameOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::BuiltinAsPtr::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::BuiltinAssignOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	builder.getRewriter().replaceOpWithNewOp<mlir::rlc::BuiltinAssignOp>(
			*this, getLhs(), getRhs());
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::AssignOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (mlir::isa<mlir::FunctionType>(getLhs().getType()) or
			mlir::isa<mlir::FunctionType>(getRhs().getType()))
	{
		return logError(
				*this, "Assigns cannot have operands that are function types");
	}
	if (getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
	{
		bool lhsIsType = isCompileTimeTypeValue(getLhs());
		bool rhsIsType = isCompileTimeTypeValue(getRhs());
		if (lhsIsType != rhsIsType or
				(not lhsIsType and getLhs().getType() != getRhs().getType()))
			return logError(
					*this,
					"cannot assign " +
							(rhsIsType ? std::string("a type")
												 : withArticle(prettyType(getRhs().getType()))) +
							" to a variable holding " +
							(lhsIsType ? std::string("a type")
												 : withArticle(prettyType(getLhs().getType()))));
	}
	builder.getRewriter().replaceOpWithNewOp<mlir::rlc::ImplicitAssignOp>(
			*this, getLhs(), getRhs());
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::MemberAccess::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	builder.getRewriter().replaceOpWithNewOp<mlir::rlc::MemberAccess>(
			*this, getValue(), getMemberIndex());
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::ValueLiteralUse::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto parameter =
			mlir::dyn_cast<mlir::rlc::TemplateParameterType>(getInputType());
	if (not parameter or not parameter.isValueParameter())
		return logError(
				*this, "Input type of a value use must be a value template parameter");
	return mlir::success();
}

mlir::rlc::FunctionOp mlir::rlc::ValueLiteralUse::getReferencedFunction(
		mlir::Type inputType, mlir::TypeRange arguments)
{
	auto literal = mlir::cast<mlir::rlc::ValueLiteralType>(inputType);
	auto reference = mlir::cast<NameLiteralAttr>(literal.getValue());
	auto name = functionReferenceName(reference);
	auto module = getOperation()->getParentOfType<mlir::ModuleOp>();
	for (auto fun : module.getOps<mlir::rlc::FunctionOp>())
	{
		// a reference names a function without overloads
		if (not matchesFunctionReference(fun, reference))
			continue;
		if (mlir::TypeRange(fun.getFunctionType().getInputs()) == arguments)
			return fun;
		auto _ = logError(
				*this,
				"The template argument " + name + " has type " +
						prettyType(fun.getFunctionType()) + ", it cannot be called with (" +
						llvm::join(
								llvm::map_range(
										arguments,
										[](mlir::Type type) { return prettyType(type); }),
								", ") +
						")");
		return nullptr;
	}
	auto _ = logError(*this, "Unknown function " + name);
	return nullptr;
}

mlir::LogicalResult mlir::rlc::IntegerLiteralUse::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (not mlir::cast<mlir::rlc::TemplateParameterType>(getInputType())
							.isIntParameter())
	{
		return logError(
				*this,
				"Input type of int literal must be a template parameter literal");
	}
	return mlir::success();
}

static bool locsAreInSameFile(mlir::Location l, mlir::Location r)
{
	auto casted1 = mlir::cast<mlir::FileLineColLoc>(l);
	auto catsed2 = mlir::cast<mlir::FileLineColLoc>(r);
	return casted1.getFilename() == catsed2.getFilename();
}

mlir::LogicalResult mlir::rlc::UnresolvedMemberAccess::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto structType = mlir::dyn_cast<mlir::rlc::ClassType>(getValue().getType());
	if (structType == nullptr)
	{
		return logError(*this, "Members of non-class types cannot be accessed");
	}

	if (getMemberName().empty())
	{
		return logError(*this, "Member accesses cannot refer to a empty name");
	}

	if (not structType.isInitialized() and
			checkActionOf(builder, structType).failed())
		return mlir::failure();

	for (const auto &index : llvm::enumerate(structType.getMembers()))
	{
		if (index.value().getName() != getMemberName())
			continue;

		auto *maybeDecl = builder.getDeclarationOfType(getValue().getType());
		if (maybeDecl != nullptr and getMemberName().starts_with("_") and
				not locsAreInSameFile(maybeDecl->getLoc(), getLoc()))
		{
			return logError(
					*this,
					"Members starting with _ are private and cannot be accessed from "
					"another module");
		}

		if (isPackParameter(index.value().getType()))
			return logError(*this, "a pack field cannot be accessed as one value");
		auto name = getMemberNameAttr();
		auto access =
				builder.getRewriter().replaceOpWithNewOp<mlir::rlc::MemberAccess>(
						*this, getValue(), index.index());
		if (llvm::any_of(
						structType.getMembers().take_front(index.index()),
						[](auto field) { return isPackParameter(field.getType()); }))
			access->setAttr("after_pack", name);
		return mlir::success();
	}

	return logError(
			*this,
			"no known member " + getMemberName() + " in struct " +
					structType.getName());
}

mlir::LogicalResult mlir::rlc::IsAlternativeTypeOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::LogicalResult::success();
}

mlir::LogicalResult mlir::rlc::typeCheck(
		mlir::Operation &op, mlir::rlc::ModuleBuilder &builder)
{
	if (not op.hasTrait<mlir::rlc::TypeCheckable::Trait>())
	{
		op.emitOpError("does not implement type check");
		return mlir::failure();
	}

	// op may be replaced, and must not be read after, but what comes before it
	// stays
	auto *block = op.getBlock();
	auto *previous = block == nullptr ? nullptr : op.getPrevNode();
	bool isMarker = mlir::isa<mlir::rlc::UnderTypeCheckMarker>(op);
	builder.getRewriter().setInsertionPoint(&op);
	if (mlir::cast<mlir::rlc::TypeCheckable>(op).typeCheck(builder).failed())
		return mlir::failure();

	auto &pending = builder.getConverter().getPendingRequirements();
	// the marker must stay the first operation of its action
	if (pending.empty() or block == nullptr or isMarker)
		return mlir::success();
	// Regions with an expression, such as the condition of an if, only hold what
	// computes it. The assumption goes before the statement they belong to.
	while (not block->empty())
	{
		auto yield = mlir::dyn_cast<mlir::rlc::Yield>(block->back());
		if (not yield or yield.getNumOperands() == 0)
			break;
		auto *parent = block->getParentOp();
		previous = parent->getPrevNode();
		block = parent->getBlock();
	}
	mlir::OpBuilder assumptions(builder.getRewriter().getContext());
	if (previous == nullptr)
		assumptions.setInsertionPointToStart(block);
	else
		assumptions.setInsertionPointAfter(previous);
	emitRequirements(
			assumptions, pending, mlir::isa<mlir::ModuleOp>(block->getParentOp()));

	return mlir::LogicalResult::success();
}

bool mlir::rlc::FunctionOp::hasResolvedSignature()
{
	if (mlir::rlc::isUnresolvedType(getFunctionType()))
		return false;
	return llvm::none_of(getTemplateParameters(), [](mlir::Attribute parameter) {
		return mlir::rlc::isUnresolvedType(
				mlir::cast<mlir::TypeAttr>(parameter).getValue());
	});
}

mlir::LogicalResult mlir::rlc::FunctionOp::typeCheckFunctionDeclaration(
		mlir::IRRewriter &rewriter, mlir::rlc::RLCTypeConverter &converter)
{
	rewriter.setInsertionPoint(*this);
	auto scopedConverter = mlir::rlc::RLCTypeConverter(&converter);
	scopedConverter.setErrorLocation(getLoc());
	llvm::SmallVector<mlir::Type, 2> checkedTemplateParameters;
	for (auto parameter : getTemplateParameters())
	{
		auto unchecked = mlir::cast<mlir::rlc::UncheckedTemplateParameterType>(
				mlir::cast<mlir::TypeAttr>(parameter).getValue());

		auto checkedParameterType = scopedConverter.convertType(unchecked);
		if (not checkedParameterType)
		{
			return mlir::failure();
		}
		checkedTemplateParameters.push_back(checkedParameterType);
		auto actualType =
				mlir::cast<mlir::rlc::TemplateParameterType>(checkedParameterType);
		scopedConverter.registerType(actualType.getName(), actualType);
	}

	auto deducedType = scopedConverter.convertType(getFunctionType());
	// converted only when the type is valid, not to report its errors twice
	auto shugarized =
			deducedType ? scopedConverter.shugarizedConvertType(getFunctionType()) : mlir::Type();
	if (deducedType == nullptr or shugarized == nullptr)
	{
		return mlir::failure();
	}
	assert(mlir::isa<mlir::FunctionType>(deducedType));
	auto fType = mlir::cast<mlir::FunctionType>(deducedType);
	if (hasUnexpandedPack(fType))
		return logError(*this, "a type pack cannot be used as a single type");
	// a template parameter declared with a type, as in fun<Int N> or
	// fun<Text T>, holds a value and cannot be the type of a value
	llvm::SmallVector<mlir::Type, 4> signature(fType.getInputs());
	llvm::append_range(signature, fType.getResults());
	for (auto type : signature)
	{
		while (auto array = mlir::dyn_cast<mlir::rlc::ArrayType>(type))
			type = array.getUnderlying();
		if (auto parameter = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(type);
				parameter and parameter.isValueParameter())
			return logError(
					*this,
					parameter.getName().str() +
							" is a value of type " + prettyType(parameter.getValueType()) +
							", it cannot be used as a type");
	}
	for (auto type : fType.getInputs())
	{
		if (mlir::isa<mlir::rlc::FrameType>(type) or
				mlir::isa<mlir::rlc::ContextType>(type))
			return mlir::rlc::logError(
					*this, "Only types in action functions can be marked as ctx or frm.");
	}
	if (fType.getNumResults() != 0 and
			(mlir::isa<mlir::rlc::FrameType>(fType.getResult(0)) or
			 mlir::isa<mlir::rlc::ContextType>(fType.getResult(0))))
		return mlir::rlc::logError(
				*this, "Only types in action functions can be marked as ctx or frm.");

	getResult().setType(fType);
	setInfoAttr(
			getInfo().replaceTypes(mlir::cast<mlir::FunctionType>(shugarized)));
	rememberWrittenTraits(*this, getTemplateParameters(), scopedConverter);
	setTemplateParametersAttr(
			rewriter.getTypeArrayAttr(checkedTemplateParameters));

	return mlir::success();
}

// Returns the region a branch point leaves, or nullptr when it is the parent.
static mlir::Region *branchRegion(mlir::RegionBranchPoint point)
{
	if (point.isParent())
		return nullptr;
	return point.getTerminatorPredecessorOrNull()->getParentRegion();
}

// Inputs of a successor: the entry block arguments of a region, none when
// control leaves the operation.
static mlir::ValueRange regionSuccessorInputs(mlir::RegionSuccessor successor)
{
	if (successor.isOperation() or successor.getSuccessor()->empty())
		return mlir::ValueRange();
	return successor.getSuccessor()->front().getArguments();
}

#define RLC_REGION_SUCCESSOR_INPUTS(OpName)                                    \
	mlir::ValueRange mlir::rlc::OpName::getSuccessorInputs(                      \
			mlir::RegionSuccessor successor)                                         \
	{                                                                            \
		return regionSuccessorInputs(successor);                                   \
	}

RLC_REGION_SUCCESSOR_INPUTS(ExpressionStatement)
RLC_REGION_SUCCESSOR_INPUTS(ShortCircuitingOr)
RLC_REGION_SUCCESSOR_INPUTS(ShortCircuitingAnd)
RLC_REGION_SUCCESSOR_INPUTS(IfStatement)
RLC_REGION_SUCCESSOR_INPUTS(ForLoopStatement)
RLC_REGION_SUCCESSOR_INPUTS(WhileStatement)
RLC_REGION_SUCCESSOR_INPUTS(ContinueStatement)
RLC_REGION_SUCCESSOR_INPUTS(BreakStatement)
RLC_REGION_SUCCESSOR_INPUTS(ReturnStatement)
RLC_REGION_SUCCESSOR_INPUTS(Yield)
RLC_REGION_SUCCESSOR_INPUTS(InitializerListOp)
RLC_REGION_SUCCESSOR_INPUTS(FormatStringOp)
RLC_REGION_SUCCESSOR_INPUTS(ExpressionBlockOp)
RLC_REGION_SUCCESSOR_INPUTS(StatementList)
RLC_REGION_SUCCESSOR_INPUTS(SubActionStatement)
RLC_REGION_SUCCESSOR_INPUTS(DeclarationStatement)
#undef RLC_REGION_SUCCESSOR_INPUTS

// The precondition receives no inputs.
mlir::ValueRange mlir::rlc::ActionStatement::getSuccessorInputs(
		mlir::RegionSuccessor successor)
{
	return mlir::ValueRange();
}

// The fields that the body sees are not the values that the condition yields.
mlir::ValueRange mlir::rlc::ForFieldStatement::getSuccessorInputs(
		mlir::RegionSuccessor successor)
{
	return mlir::ValueRange();
}

// Leaving any region yields the results of the operation.
mlir::ValueRange mlir::rlc::ActionsStatement::getSuccessorInputs(
		mlir::RegionSuccessor successor)
{
	if (successor.isOperation())
		return getOperation()->getResults();
	return regionSuccessorInputs(successor);
}

void mlir::rlc::ActionsStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	// every region can be executed at most one.
	invocationBounds.append(getRegions().size(), mlir::InvocationBounds(0, 1));
}

mlir::MutableOperandRange mlir::rlc::Yield::getMutableSuccessorOperands(
		mlir::RegionSuccessor point)
{
	return getArgumentsMutable().slice(0, 0);
}

void mlir::rlc::ActionsStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// from the op you can jump to any region
	if (succ.isParent())
		for (auto *region : getRegions())
			regions.push_back(mlir::RegionSuccessor(region));

	// from any region you jump out
	if (not succ.isParent())
		regions.push_back(mlir::RegionSuccessor(getOperation()));
}

void mlir::rlc::ActionStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	if (not getPrecondition().empty())
		invocationBounds.push_back(mlir::InvocationBounds(1, 1));
}

void mlir::rlc::ActionStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	if (succ.isParent())
	{
		if (not getPrecondition().empty())
			regions.push_back(mlir::RegionSuccessor(&getPrecondition()));
		else
			regions.push_back(mlir::RegionSuccessor(getOperation()));

		return;
	}

	regions.push_back(mlir::RegionSuccessor(getOperation()));
}

void mlir::rlc::DeclarationStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));
}

void mlir::rlc::DeclarationStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// When you hit a declaration you jump into the single body block
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getBody()));

	// when you are done with the region, you get out back to the statement
	if (not succ.isParent())
		regions.push_back(mlir::RegionSuccessor(getOperation()));
}

void mlir::rlc::StatementList::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));
}

void mlir::rlc::StatementList::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// When you hit a statement you jump into the single body block
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getBody()));

	// when you are done with the region, you get out back to the statement
	if (not succ.isParent())
		regions.push_back(mlir::RegionSuccessor(getOperation()));
}

void mlir::rlc::Yield::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	if (not getOnEnd().empty())
		invocationBounds.push_back(mlir::InvocationBounds(1, 1));
}

void mlir::rlc::Yield::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// When you hit a yield you jump into the single body block
	if (succ.isParent())
	{
		if (not getOnEnd().empty())
		{
			regions.push_back(mlir::RegionSuccessor(&getOnEnd()));
		}
		else
		{
			regions.push_back(mlir::RegionSuccessor(getOperation()));
		}
	}

	// when you are done with the region, you get out back to yield
	if (not succ.isParent())
		regions.push_back(mlir::RegionSuccessor(getOperation()));
}

void mlir::rlc::Yield::getSuccessorRegions(
		llvm::ArrayRef<::mlir::Attribute> operands,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	llvm::cast<::mlir::RegionBranchOpInterface>((*this)->getParentOp())
			.getSuccessorRegions(
					mlir::RegionBranchPoint(
							llvm::cast<mlir::RegionBranchTerminatorOpInterface>(
									getOperation())),
					regions);
}

mlir::Type mlir::rlc::TypeAliasOp::getDeclaredType()
{
	return mlir::rlc::AliasType::get(getName(), getAliased());
}

std::optional<mlir::rlc::SourceRangeAttr>
mlir::rlc::TypeAliasOp::getDeclarationLocation()
{
	return getDeclaredNameLocation();
}

mlir::Type mlir::rlc::ClassDeclaration::getDeclaredType()
{
	return getResult().getType();
}

std::optional<mlir::rlc::SourceRangeAttr>
mlir::rlc::ClassDeclaration::getDeclarationLocation()
{
	return getTypeLocation();
}

void mlir::rlc::ReturnStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));
}

void mlir::rlc::ReturnStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// When you hit a return statement you jump into the single body block
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getBody()));

	// when you are done with the region, you don't go anywhere!
}

void mlir::rlc::ExpressionStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));
}

void mlir::rlc::InitializerListOp::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));
}

void mlir::rlc::InitializerListOp::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// When you hit a initializer list you jump into the single body block
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getBody()));

	// when you are done with the region, you get out back to initializer list
	if (not succ.isParent())
		regions.push_back(mlir::RegionSuccessor(getOperation()));
}

void mlir::rlc::FormatStringOp::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));
}

void mlir::rlc::FormatStringOp::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// the body runs once each time the format string is evaluated, then
	// control goes back to the format string, which yields the built string
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getBody()));
	else
		regions.push_back(mlir::RegionSuccessor(getOperation()));
}

void mlir::rlc::ExpressionBlockOp::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));
}

void mlir::rlc::ExpressionBlockOp::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// the body runs once each time the expression is evaluated, then control
	// goes back to the expression, which yields the built value
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getBody()));
	else
		regions.push_back(mlir::RegionSuccessor(getOperation()));
}

void mlir::rlc::ExpressionStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// When you hit a expression statement you jump into the single body block
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getBody()));

	// when you are done with the region, you get out back to
	// ExpressionStatement
	if (not succ.isParent())
		regions.push_back(mlir::RegionSuccessor(getOperation()));
}

void mlir::rlc::IfStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	// executes the precondition once
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));

	// executes the then else blocks zero times or one time
	invocationBounds.push_back(mlir::InvocationBounds(0, 1));
	invocationBounds.push_back(mlir::InvocationBounds(0, 1));
}

void mlir::rlc::IfStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// When you hit a if statement you jump into the precondition
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getCondition()));

	// from the condition, you can jump to the then or else branch
	if (branchRegion(succ) == &getCondition())
	{
		regions.push_back(mlir::RegionSuccessor(&getTrueBranch()));
		regions.push_back(mlir::RegionSuccessor(&getElseBranch()));
	}

	// from the then and else branch you go back out
	if (branchRegion(succ) == &getTrueBranch() or
			branchRegion(succ) == &getElseBranch())
	{
		regions.push_back(mlir::RegionSuccessor(getOperation()));
	}
}

void mlir::rlc::SubActionStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	if (getRunOnce())
		invocationBounds.push_back(mlir::InvocationBounds(1, 1));
	else
		invocationBounds.push_back(mlir::InvocationBounds(0, std::nullopt));
}

void mlir::rlc::ShortCircuitingOr::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	// executes the lhs once
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));

	// executes the rhs once or zero times
	invocationBounds.push_back(mlir::InvocationBounds(0, 1));
}

void mlir::rlc::ContinueStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	// executes the on_exit_scope code once
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));
}

void mlir::rlc::ContinueStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getOnEnd()));

	if (branchRegion(succ) == &getOnEnd())
	{
		regions.push_back(mlir::RegionSuccessor(getOperation()));
	}
}

void mlir::rlc::BreakStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	// executes the on_exit_scope code once
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));
}

void mlir::rlc::BreakStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getOnEnd()));

	if (branchRegion(succ) == &getOnEnd())
	{
		regions.push_back(mlir::RegionSuccessor(getOperation()));
	}
}

void mlir::rlc::ShortCircuitingAnd::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	// executes the lhs once
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));

	// executes the rhs once or zero times
	invocationBounds.push_back(mlir::InvocationBounds(0, 1));
}

void mlir::rlc::ShortCircuitingOr::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// when you reach the op, you jump in to the right hand
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getLhs()));

	// from the LHS region you can either jump out, or to the lhs region
	if (branchRegion(succ) == &getLhs())
	{
		regions.push_back(mlir::RegionSuccessor(&getRhs()));
		regions.push_back(mlir::RegionSuccessor(getOperation()));
	}

	// from the RHS region you jump to the exit
	if (branchRegion(succ) == &getRhs())
	{
		regions.push_back(mlir::RegionSuccessor(getOperation()));
	}
}

void mlir::rlc::ShortCircuitingAnd::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// when you reach the op, you jump in to the right hand
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getLhs()));

	// from the LHS region you can either jump out, or to the lhs region
	if (branchRegion(succ) == &getLhs())
	{
		regions.push_back(mlir::RegionSuccessor(&getRhs()));
		regions.push_back(mlir::RegionSuccessor(getOperation()));
	}

	// from the RHS region you jump to the exit
	if (branchRegion(succ) == &getRhs())
	{
		regions.push_back(mlir::RegionSuccessor(getOperation()));
	}
}

void mlir::rlc::SubActionStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getBody()));

	if (not succ.isParent())
	{
		regions.push_back(mlir::RegionSuccessor(getOperation()));
	}
}

void mlir::rlc::ForLoopStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	// executes the body any amount of time
	invocationBounds.push_back(mlir::InvocationBounds(0, std::nullopt));
}

void mlir::rlc::ForLoopStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// When you hit a for statement you jump into the expression
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getBody()));

	// from the condition, you can jump out or to the body
	if (branchRegion(succ) == &getBody())
	{
		regions.push_back(mlir::RegionSuccessor(&getBody()));
		regions.push_back(mlir::RegionSuccessor(getOperation()));
	}
}

void mlir::rlc::ForFieldStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	invocationBounds.push_back(mlir::InvocationBounds(1, 1));
	// once for each field
	invocationBounds.push_back(mlir::InvocationBounds(0, std::nullopt));
}

void mlir::rlc::ForFieldStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	if (succ.isParent())
	{
		regions.push_back(mlir::RegionSuccessor(&getCondition()));
		return;
	}

	// after the condition and after each field comes a field, or the end
	regions.push_back(mlir::RegionSuccessor(&getBody()));
	regions.push_back(mlir::RegionSuccessor(getOperation()));
}

void mlir::rlc::WhileStatement::getRegionInvocationBounds(
		llvm::ArrayRef<mlir::Attribute> operands,
		llvm::SmallVectorImpl<mlir::InvocationBounds> &invocationBounds)
{
	// executes the precondition once or more
	invocationBounds.push_back(mlir::InvocationBounds(1, std::nullopt));

	// executes the body any amount of time
	invocationBounds.push_back(mlir::InvocationBounds(0, std::nullopt));
}

void mlir::rlc::WhileStatement::getSuccessorRegions(
		mlir::RegionBranchPoint succ,
		llvm::SmallVectorImpl<::mlir::RegionSuccessor> &regions)
{
	// When you hit a for statement you jump into the precondition
	if (succ.isParent())
		regions.push_back(mlir::RegionSuccessor(&getCondition()));

	// from the condition, you can jump out or to the body
	if (branchRegion(succ) == &getCondition())
	{
		regions.push_back(mlir::RegionSuccessor(&getBody()));
		regions.push_back(mlir::RegionSuccessor(getOperation()));
	}

	// from the body you jump to the condition
	if (branchRegion(succ) == &getBody())
	{
		regions.push_back(mlir::RegionSuccessor(&getCondition()));
	}
}

mlir::SuccessorOperands mlir::rlc::Branch::getSuccessorOperands(unsigned index)
{
	return mlir::SuccessorOperands(
			mlir::MutableOperandRange(getOperation(), 0, 0));
}

mlir::SuccessorOperands mlir::rlc::CondBranch::getSuccessorOperands(
		unsigned index)
{
	return mlir::SuccessorOperands(
			mlir::MutableOperandRange(getOperation(), 0, 0));
}

mlir::SuccessorOperands mlir::rlc::FlatActionStatement::getSuccessorOperands(
		unsigned index)
{
	return mlir::SuccessorOperands(
			mlir::MutableOperandRange(getOperation(), 0, 0));
}

mlir::SuccessorOperands mlir::rlc::SelectBranch::getSuccessorOperands(
		unsigned index)
{
	return mlir::SuccessorOperands(
			mlir::MutableOperandRange(getOperation(), 0, 0));
}

mlir::FailureOr<llvm::SmallVector<mlir::rlc::TemplateParameterType, 4>>
mlir::rlc::UncheckedTraitDefinition::convertTemplateParameters(
		mlir::rlc::RLCTypeConverter &converter)
{
	converter.setErrorLocation(getLoc());
	auto refuse = [&](llvm::StringRef name) {
		mlir::emitError(getLoc())
				<< "the parameter " << name
				<< " of a trait can be a type or a value, as in trait<Int N, T>";
		return mlir::failure();
	};
	llvm::StringSet<> traits;
	auto module = (*this)->getParentOfType<mlir::ModuleOp>();
	for (auto trait : module.getOps<UncheckedTraitDefinition>())
		traits.insert(trait.getName());
	for (auto trait : module.getOps<TraitDefinition>())
		traits.insert(trait.getMetaType().getName());
	llvm::SmallVector<mlir::rlc::TemplateParameterType, 4> toReturn;
	for (auto type : getTemplateParameters().getAsValueRange<mlir::TypeAttr>())
	{
		auto written = mlir::cast<UncheckedTemplateParameterType>(type);
		if (traits.contains(written.getTrait().getValue()))
			return refuse(written.getName());
		auto parameter = mlir::dyn_cast_or_null<mlir::rlc::TemplateParameterType>(
				converter.convertType(type));
		if (not parameter)
			return mlir::failure();
		if (parameter.getTrait() or parameter.getIsPack())
			return refuse(parameter.getName());
		toReturn.push_back(parameter);
		converter.registerType(parameter.getName(), parameter);
	}
	if (toReturn.back().isValueParameter())
	{
		mlir::emitError(getLoc())
				<< "the last parameter of a trait is the type that has it, so "
				<< toReturn.back().getName() << " cannot be a value";
		return mlir::failure();
	}
	return toReturn;
}

mlir::LogicalResult mlir::rlc::FunctionOp::isTemplate()
{
	if (isTemplateType(getFunctionType()).succeeded())
		return mlir::success();

	for (auto t : getTemplateParameters())
		if (isTemplateType(mlir::cast<mlir::TypeAttr>(t).getValue()).succeeded())
			return mlir::success();

	return mlir::failure();
}

mlir::OpFoldResult mlir::rlc::ConstantGlobalOp::fold(
		mlir::rlc::ConstantGlobalOp::FoldAdaptor attr)
{
	// ConstantLike requires folding to an attribute. For a global initialized
	// by a call this is the symbol of the function, so two globals initialized
	// by the same function may be merged, which is fine since both are
	// constants holding the same value.
	return getValuesAttr();
}

mlir::OpFoldResult mlir::rlc::Constant::fold(
		mlir::rlc::ConstantGenericAdaptor<llvm::ArrayRef<mlir::Attribute>> attr)
{
	return getValueAttr();
}

mlir::OpFoldResult mlir::rlc::MinusOp::fold(
		mlir::rlc::MinusOpGenericAdaptor<llvm::ArrayRef<mlir::Attribute>> attr)
{
	if (attr.getLhs() == nullptr)
		return nullptr;
	if (auto castedLHS = mlir::dyn_cast<mlir::IntegerAttr>(attr.getLhs()))
	{
		return mlir::IntegerAttr::get(
				castedLHS.getType(), -1 * castedLHS.getValue());
	}

	if (auto castedLHS = mlir::dyn_cast<mlir::FloatAttr>(attr.getLhs()))
	{
		auto copy = castedLHS.getValue();
		copy.changeSign();
		return mlir::FloatAttr::get(castedLHS.getType(), copy);
	}

	return nullptr;
}

mlir::OpFoldResult mlir::rlc::InitializerListOp::fold(
		mlir::rlc::InitializerListOpGenericAdaptor<llvm::ArrayRef<mlir::Attribute>>
				attr)
{
	// if any operatation in the body is not foldable, we can't be turned into a
	// constant
	for (auto &op : getBody().getOps())
	{
		if (llvm::isa<mlir::rlc::Yield>(op))
			continue;
		llvm::SmallVector<mlir::OpFoldResult, 4> attr;
		if (op.fold(attr).failed() or attr.empty())
			return nullptr;
	}
	auto yield =
			mlir::dyn_cast<mlir::rlc::Yield>(getBody().front().getTerminator());
	llvm::SmallVector<mlir::Attribute> toReturn;
	for (auto arg : yield.getArguments())
	{
		llvm::SmallVector<mlir::OpFoldResult, 4> attr;
		// if it is a argument, do nothing
		if (arg.getDefiningOp() == nullptr)
			return nullptr;

		auto res = arg.getDefiningOp()->fold(attr);
		if (res.failed())
			return nullptr;
		assert(attr.size() == 1);
		assert(not attr[0].isNull());
		toReturn.push_back(mlir::cast<mlir::Attribute>(attr[0]));
	}

	return mlir::ArrayAttr::get(getContext(), toReturn);
}

size_t mlir::rlc::EnumDeclarationOp::countFields()
{
	auto range = getBody().front().getOps<mlir::rlc::EnumFieldDeclarationOp>();
	return std::distance(range.begin(), range.end());
}

llvm::SmallVector<mlir::rlc::ClassFieldDeclarationAttr, 4>
mlir::rlc::ClassDeclaration::getMemberFields()
{
	llvm::SmallVector<mlir::rlc::ClassFieldDeclarationAttr, 4> outs;
	for (auto member : getBody().getOps<mlir::rlc::ClassFieldDeclaration>())
		outs.push_back(member.getDeclaration());

	return outs;
}

mlir::rlc::ClassFieldDeclarationAttr
mlir::rlc::ClassDeclaration::getMemberField(size_t i)
{
	return getMemberFields()[i];
}

void mlir::rlc::ExplicitConstructOp::setArgAttrsAttr(mlir::ArrayAttr attr) {}
void mlir::rlc::ExplicitConstructOp::setResAttrsAttr(mlir::ArrayAttr attr) {}
mlir::Attribute mlir::rlc::ExplicitConstructOp::removeArgAttrsAttr()
{
	return nullptr;
}
mlir::Attribute mlir::rlc::ExplicitConstructOp::removeResAttrsAttr()
{
	return nullptr;
}

mlir::ArrayAttr mlir::rlc::ExplicitConstructOp::getArgAttrsAttr()
{
	return mlir::ArrayAttr::get(getContext(), {});
}

mlir::ArrayAttr mlir::rlc::ExplicitConstructOp::getResAttrsAttr()
{
	return mlir::ArrayAttr::get(getContext(), {});
}

llvm::SmallVector<mlir::Type, 2> mlir::rlc::MemberAccess::getUsedTypes()
{
	llvm::SmallVector<mlir::Type, 2> toReturn;
	if (auto casted = mlir::dyn_cast<mlir::rlc::ClassType>(getValue().getType()))
	{
		toReturn.push_back(casted);
	}
	return toReturn;
}

llvm::SmallVector<mlir::Operation *, 2>
mlir::rlc::MemberAccess::getUsedOperations()
{
	return {};
}

llvm::SmallVector<mlir::Type, 2> mlir::rlc::CallOp::getUsedTypes()
{
	return {};
}

llvm::SmallVector<mlir::Operation *, 2> mlir::rlc::CallOp::getUsedOperations()
{
	llvm::SmallVector<mlir::Operation *, 2> toReturn;
	if (auto casted = mlir::dyn_cast_or_null<mlir::rlc::TemplateInstantiationOp>(
					getCallee().getDefiningOp()))
		toReturn.push_back(casted.getInputTemplate().getDefiningOp());
	// a function received as an argument has none
	else if (auto *function = getCallee().getDefiningOp())
		toReturn.push_back(function);
	return toReturn;
}

mlir::Block *mlir::rlc::SelectBranch::getSuccessorFromIndex(int64_t index)
{
	auto iter = llvm::find(
			getIndexes(),
			mlir::IntegerAttr::get(mlir::IntegerType::get(getContext(), 64), index));
	if (iter == getIndexes().end())
		return nullptr;
	return getSuccessor(std::distance(getIndexes().begin(), iter));
}

mlir::LogicalResult mlir::rlc::ReturnTypeStatement::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (not getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
		return mlir::rlc::logError(
				*this, "a type can only be returned by a compile time function");

	builder.getConverter().setErrorLocation(getLoc());
	auto deducedType = builder.getConverter().convertType(getReturned());
	// converted only when the type is valid, not to report its errors twice
	auto shugarizedType =
			deducedType ? builder.getConverter().shugarizedConvertType(getReturned()) : mlir::Type();
	if (deducedType == nullptr or shugarizedType == nullptr)
		return mlir::rlc::logRemark(*this, "In return statement");

	if (hasUnexpandedPack(deducedType))
		return logError(*this, "a type pack cannot be returned as a single type");
	setReturned(deducedType);
	setShugarizedTypeAttr(getShugarizedType().replaceType(shugarizedType));

	auto &traits = getContext()->getLoadedDialect<RLCDialect>()->mapTraits;
	auto map =
			getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>();
	auto trait = traits.find(map.getUnmangledName());
	if (trait != traits.end())
	{
		auto &rewriter = builder.getRewriter();
		mlir::OpBuilder::InsertionGuard guard(rewriter);
		rewriter.setInsertionPoint(getOperation());
		markSynthetic(mlir::rlc::RequireOp::create(
				rewriter,
				getShugarizedType().getLocation().getStart(),
				mlir::TypeAttr::get(deducedType),
				trait->second,
				map.getUnmangledNameAttr()));
	}
	return mlir::success();
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::ReturnTypeStatement::getShugarizedTypes()
{
	return { getShugarizedType() };
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::CompileTimeFunctionOp::getShugarizedTypes()
{
	llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2> toReturn;

	if (getInfo().getShugarizedReturnType() != nullptr)
		toReturn.push_back(getInfo().getShugarizedReturnType());

	for (auto parameter : getInfo().getArguments())
		if (parameter.getShugarizedType() != nullptr)
			toReturn.push_back(parameter.getShugarizedType());
	return toReturn;
}

mlir::LogicalResult mlir::rlc::RequireOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::StaticPrintOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	if (getPrintedType().has_value())
	{
		builder.getConverter().setErrorLocation(getLoc());
		auto deducedType = builder.getConverter().convertType(*getPrintedType());
		// converted only when the type is valid, not to report its errors twice
		auto shugarizedType =
				deducedType ? builder.getConverter().shugarizedConvertType(*getPrintedType()) : mlir::Type();
		if (deducedType == nullptr or shugarizedType == nullptr)
			return mlir::rlc::logRemark(*this, "In static_print");
		setPrintedTypeAttr(mlir::TypeAttr::get(deducedType));
		setShugarizedTypeAttr(getShugarizedTypeAttr().replaceType(shugarizedType));
	}
	else
	{
		auto _ = builder.addSymbolTable();
		for (auto *op : ops(getBody()))
			if (mlir::rlc::typeCheck(*op, builder).failed())
				return mlir::failure();
	}

	// inside compile time functions the arguments are known only when a call
	// is evaluated, in templates when they are instantiated.
	if (getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>() or
			mlir::rlc::dependsOnTemplateParameters(getOperation()))
		return mlir::success();

	mlir::Operation *nonEvaluable = nullptr;
	getBody().walk([&](mlir::Operation *op) {
		auto evaluable = mlir::dyn_cast<mlir::rlc::CompileTimeEvaluable>(op);
		if (evaluable and evaluable.isCompileTimeEvaluable())
			return mlir::WalkResult::advance();
		nonEvaluable = op;
		return mlir::WalkResult::interrupt();
	});
	if (nonEvaluable != nullptr)
	{
		mlir::emitError(nonEvaluable->getLoc())
				<< "this value is not known at compile time";
		return mlir::failure();
	}

	mlir::rlc::CompileTimeEvaluator evaluator(
			getOperation()->getParentOfType<mlir::ModuleOp>(), getLoc());
	return evaluate(evaluator);
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::StaticPrintOp::getShugarizedTypes()
{
	if (getShugarizedType().has_value())
		return { *getShugarizedType() };
	return {};
}

bool mlir::rlc::isCallToCompileTimeFunction(mlir::rlc::CallOp call)
{
	if (call.getIsMemberCall())
		return false;
	auto callee =
			call.getCallee().getDefiningOp<mlir::rlc::UnresolvedReference>();
	if (not callee)
		return false;
	auto module = call->getParentOfType<mlir::ModuleOp>();
	return module and
				 mlir::rlc::lookUpCompileTimeSignature(module, callee.getName());
}

mlir::rlc::TypeExpressionOp mlir::rlc::resolveCompileTimeTypeArgument(
		mlir::rlc::UnresolvedReference reference, mlir::rlc::ModuleBuilder &builder)
{
	bool isArgument =
			llvm::any_of(reference.getResult().getUses(), [](mlir::OpOperand &use) {
				auto call = mlir::dyn_cast<mlir::rlc::CallOp>(use.getOwner());
				return call and use.get() != call.getCallee() and
							 isCallToCompileTimeFunction(call);
			});
	// compile time functions can store types in variables, as in let F = Int
	if (not isArgument and
			not reference->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
		return nullptr;

	auto start = mlir::dyn_cast<mlir::FileLineColLoc>(reference.getLoc());
	if (not start)
		return nullptr;
	auto end = mlir::FileLineColLoc::get(
			start.getFilename(),
			start.getLine(),
			start.getColumn() + reference.getName().size());

	auto *context = reference.getContext();
	auto written =
			mlir::rlc::ScalarUseType::get(context, reference.getName(), 0, {});
	{
		// not a type either, the caller reports the missing value
		mlir::ScopedDiagnosticHandler silence(
				context, [](mlir::Diagnostic &) { return mlir::success(); });
		if (builder.getConverter().convertType(written) == nullptr)
			return nullptr;
	}

	builder.getRewriter().setInsertionPoint(reference);
	return builder.getRewriter().create<mlir::rlc::TypeExpressionOp>(
			reference.getLoc(),
			mlir::rlc::UnknownType::get(context),
			mlir::rlc::ShugarizedTypeAttr::get(
					context, mlir::rlc::SourceRangeAttr::get(start, end), written),
			false);
}

mlir::LogicalResult mlir::rlc::TypeExpressionOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	builder.getConverter().setErrorLocation(getLoc());
	auto written = getShugarizedType().getType();
	auto deducedType = builder.getConverter().convertType(written);
	// converted only when the type is valid, not to report its errors twice
	auto shugarizedType =
			deducedType ? builder.getConverter().shugarizedConvertType(written) : mlir::Type();
	if (deducedType == nullptr or shugarizedType == nullptr)
		return mlir::rlc::logRemark(*this, "In type argument");

	setShugarizedTypeAttr(getShugarizedType().replaceType(shugarizedType));
	getResult().setType(deducedType);

	// compile time functions can store types in variables
	if (getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
		return mlir::success();
	for (auto *user : getResult().getUsers())
	{
		auto call = mlir::dyn_cast<mlir::rlc::CallOp>(user);
		if (mlir::isa<mlir::rlc::CompileTimeCallOp>(user) or
				(call and isCallToCompileTimeFunction(call)))
			continue;
		return mlir::rlc::logError(
				*this,
				"types can only be passed as arguments to compile time functions");
	}
	return mlir::success();
}

llvm::SmallVector<mlir::rlc::ShugarizedTypeAttr, 2>
mlir::rlc::TypeExpressionOp::getShugarizedTypes()
{
	return { getShugarizedType() };
}

bool mlir::rlc::detail::isInsideCompileTimeFunction(mlir::Operation *op)
{
	return op->getParentOfType<mlir::rlc::CompileTimeFunctionOp>() != nullptr;
}

bool mlir::rlc::isCompileTimeTypeValue(mlir::Value value)
{
	if (value.getDefiningOp<mlir::rlc::TypeExpressionOp>())
		return true;
	// an element of a list of types
	if (mlir::isa<mlir::rlc::TypeType>(value.getType()))
		return true;
	// a type parameter of a compile time function, or a local holding a type
	auto parameter =
			mlir::dyn_cast<mlir::rlc::TemplateParameterType>(value.getType());
	if (not parameter or parameter.isValueParameter())
		return false;
	auto *region = value.getParentRegion();
	return region != nullptr and
				 region->getParentOfType<mlir::rlc::CompileTimeFunctionOp>() !=
						 nullptr;
}

static bool isTypeArgument(mlir::Value argument)
{
	return mlir::rlc::isCompileTimeTypeValue(argument);
}

mlir::LogicalResult mlir::rlc::CompileTimeCallOp::typeCheck(
		mlir::rlc::ModuleBuilder &builder)
{
	auto module = getOperation()->getParentOfType<mlir::ModuleOp>();
	auto fType = mlir::rlc::lookUpCompileTimeSignature(module, getCalleeName());
	if (fType == nullptr)
		return logError(
				*this, "No known compile time function named " + getCalleeName());

	if (fType.getNumInputs() != getArgs().size())
		return logError(
				*this,
				"compile time function " + getCalleeName() + " expects " +
						llvm::Twine(fType.getNumInputs()) + " arguments, but " +
						llvm::Twine(getArgs().size()) + " were provided");

	for (auto [index, argument, kind] :
			 llvm::enumerate(getArgs(), fType.getInputs()))
	{
		bool isType = isTypeArgument(argument);
		if (mlir::isa<mlir::rlc::TypeType>(kind))
		{
			if (isType)
				continue;
			return logError(
					*this,
					"argument " + llvm::Twine(index + 1) + " of compile time function " +
							getCalleeName() + " must be a type, write it as type X");
		}
		if (isType or argument.getType() != kind)
			return logError(
					*this,
					"argument " + llvm::Twine(index + 1) + " of compile time function " +
							getCalleeName() + " must be " +
							mlir::rlc::withArticle(prettyType(kind)));
	}

	auto resultKind = fType.getResult(0);
	bool locationOperand = llvm::any_of(getResult().getUsers(), [](mlir::Operation *user) {
		auto call = mlir::dyn_cast<mlir::rlc::CallOp>(user);
		if (not call or call.getIsMemberCall())
			return false;
		auto ref = call.getCallee().getDefiningOp<mlir::rlc::UnresolvedReference>();
		return ref and ref.getName() == "source_location" and
					 mlir::rlc::isCompileTimeBuiltin(
							 call->getParentOfType<mlir::ModuleOp>(), ref.getName());
	});
	// compile time functions can store the type in a variable, as in
	// let E = element_type(T)
	bool insideCompileTimeFunction =
			getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>() !=
			nullptr;
	if (mlir::isa<mlir::rlc::TypeType>(resultKind) and
			(insideCompileTimeFunction or locationOperand or
			 getOperation()->getParentOfType<mlir::rlc::StaticPrintOp>()))
	{
		getResult().setType(resultKind);
		return mlir::success();
	}
	if (mlir::isa<mlir::rlc::VoidType>(resultKind) and insideCompileTimeFunction)
	{
		getResult().setType(resultKind);
		return mlir::success();
	}
	if (mlir::isa<mlir::rlc::TypeType>(resultKind))
		return logError(
				*this,
				"compile time function " + getCalleeName() +
						" returns a type, it can only be called where a type is "
						"expected");
	if (mlir::isa<mlir::rlc::VoidType>(resultKind))
		return logError(
				*this,
				"compile time function " + getCalleeName() +
						" returns nothing, it can only be called inside compile time "
						"functions");
	getResult().setType(resultKind);

	// inside compile time functions the arguments are known only when a call
	// is evaluated.
	if (getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
		return mlir::success();

	// instances of classes created at compile time can only be printed, they
	// are evaluated with the static_print that contains them
	if (mlir::isa<mlir::rlc::ClassType>(resultKind))
	{
		if (getOperation()->getParentOfType<mlir::rlc::StaticPrintOp>())
			return mlir::success();
		return logError(
				*this,
				getCalleeName() + " returns an instance of " + prettyType(resultKind) +
						", which can only be used in compile time functions and "
						"static_print");
	}

	// lists exist only during compilation
	if (mlir::isa<mlir::rlc::ArrayType>(resultKind) and
			not getOperation()->getParentOfType<mlir::rlc::StaticPrintOp>())
		return logError(
				*this,
				getCalleeName() +
						" returns a list, which can only be used in compile time "
						"functions and static_print");

	// evaluated when the template is instantiated
	if (mlir::rlc::dependsOnTemplateParameters(getOperation()))
		return mlir::success();

	// evaluated when the loop is expanded
	if (mlir::rlc::dependsOnFieldLoop(getOperation()))
		return mlir::success();

	mlir::rlc::CompileTimeEvaluator evaluator(module, getLoc());
	auto value = evaluator.evaluateExpression(getResult());
	if (mlir::failed(value))
		return mlir::failure();
	setValueAttr(*value);
	return mlir::success();
}

bool mlir::rlc::dependsOnTemplateParameters(mlir::Operation *op)
{
	auto fun = op->getParentOfType<mlir::rlc::FunctionOp>();
	if (not fun or fun.isTemplate().failed())
		return false;
	auto isDependent = [](mlir::Type type) {
		return mlir::rlc::isTemplateType(type).succeeded();
	};
	// A nested type call has the result kind "type" even when its input
	// depends on a template parameter, e.g. source_location(events(K)).
	for (auto operand : op->getOperands())
		if (auto call = operand.getDefiningOp<mlir::rlc::CompileTimeCallOp>())
			if (dependsOnTemplateParameters(call.getOperation()))
				return true;
	bool dependent = false;
	op->walk([&](mlir::Operation *nested) {
		dependent |= llvm::any_of(nested->getOperandTypes(), isDependent) or
								 llvm::any_of(nested->getResultTypes(), isDependent);
		for (auto attr : nested->getAttrs())
			if (auto typeAttr = mlir::dyn_cast<mlir::TypeAttr>(attr.getValue()))
				dependent |= isDependent(typeAttr.getValue());
	});
	return dependent;
}
