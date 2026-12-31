/*
Copyright 2026 Massimo Fioravanti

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
#include "Validators.hpp"

#include "ActionResumptions.hpp"
#include "GeneratedCode.hpp"
#include "llvm/ADT/StringExtras.h"
#include "mlir/IR/IRMapping.h"
#include "rlc/dialect/EntryPoint.hpp"
#include "rlc/dialect/SymbolTable.h"

namespace mlir::rlc
{
	// These attributes are removed by defineValidators.
	//
	// on a statement written by the user: the class it fills
	static constexpr llvm::StringLiteral ownClassAttr = "validators_class";
	// on an action function: for each of its actions, what its function returns,
	// or a unit if no frame gives a validator to that action
	static constexpr llvm::StringLiteral returnTypesAttr = "validators_types";
	// on an action function with @classes: its FrameNoValidators and its
	// ResumptionFrameValidators
	static constexpr llvm::StringLiteral noneAttr = "no_validators";
	static constexpr llvm::StringLiteral resumptionAttr = "resumption_validators";

	using Types = llvm::SmallVector<mlir::Type, 2>;

	// ------------------------------------------------------------- types

	// the classes that a value returned by one of the functions can hold
	static Types classesIn(mlir::Type returned)
	{
		if (auto alternative = mlir::dyn_cast_or_null<AlternativeType>(returned))
			return Types(alternative.getUnderlying());
		if (returned)
			return { returned };
		return {};
	}

	static void addNew(Types& types, llvm::ArrayRef<mlir::Type> added)
	{
		for (auto type : added)
			if (not llvm::is_contained(types, type))
				types.push_back(type);
	}

	// The call can child.action(...) in the precondition of a statement that
	// forwards it.
	static CallOp forwardedCall(ActionStatement statement)
	{
		auto yield =
				mlir::cast<Yield>(statement.getPrecondition().front().getTerminator());
		return yield.getArguments().front().getDefiningOp<CallOp>();
	}

	// the action of the child that statement forwards
	static mlir::OpResult forwardedAction(ActionStatement statement)
	{
		auto can = forwardedCall(statement).getCallee().getDefiningOp<CanOp>();
		return mlir::cast<mlir::OpResult>(can.getCallee());
	}

	static size_t indexOfAction(mlir::OpResult action)
	{
		auto function = mlir::cast<ActionFunction>(action.getOwner());
		auto first = mlir::cast<mlir::OpResult>(function.getActions().front());
		return action.getResultNumber() - first.getResultNumber();
	}

	// null when the action has no validators
	static mlir::Type returnTypeOf(ActionFunction function, size_t action)
	{
		auto types = function->getAttrOfType<mlir::ArrayAttr>(returnTypesAttr);
		if (auto type = mlir::dyn_cast<mlir::TypeAttr>(types[action]))
			return type.getValue();
		return nullptr;
	}

	static mlir::Type returnTypeOf(mlir::OpResult action)
	{
		return returnTypeOf(
				mlir::cast<ActionFunction>(action.getOwner()), indexOfAction(action));
	}

	Types validatorsOfStatement(ActionStatement statement)
	{
		if (auto own = statement->getAttrOfType<mlir::TypeAttr>(ownClassAttr))
			return { own.getValue() };
		if (not isSynthetic(statement))
			return {};
		return classesIn(returnTypeOf(forwardedAction(statement)));
	}

	// the types of the arguments of action, which begin with the frame
	static Types argumentTypes(mlir::Value action)
	{
		Types types;
		for (auto type :
				 mlir::cast<mlir::FunctionType>(action.getType()).getInputs())
			types.push_back(decayCtxFrmType(type));
		return types;
	}

	static std::string privateName(llvm::StringRef action)
	{
		return ("_validators_" + action).str();
	}

	// -------------------------------------------------------- conditions

	namespace
	{
		// one of the expressions in the braces of an action
		struct Condition
		{
			mlir::Block* block;
			mlir::Value value;
			// null when the condition is a Bool
			ConditionOp validator;
		};
	}	 // namespace

	// The conditions of a block, in the order they are written. The parser nests
	// those after the first as in (and x, (and y, z)).
	static void collectConditions(
			mlir::Block& block, llvm::SmallVectorImpl<Condition>& out)
	{
		auto yield = mlir::cast<Yield>(block.getTerminator());
		if (yield.getArguments().empty())
			return;
		auto value = yield.getArguments().front();
		if (auto condition = value.getDefiningOp<ConditionOp>())
		{
			out.push_back({ &block, condition.getValidator(), condition });
			return;
		}
		auto both = value.getDefiningOp<ShortCircuitingAnd>();
		bool holdsValidators = both and both.walk([](ConditionOp) {
																					return mlir::WalkResult::interrupt();
																				})
																				.wasInterrupted();
		if (holdsValidators)
		{
			collectConditions(both.getLhs().front(), out);
			collectConditions(both.getRhs().front(), out);
			return;
		}
		out.push_back({ &block, value, nullptr });
	}

	static llvm::SmallVector<Condition, 4> conditionsOf(ActionStatement statement)
	{
		llvm::SmallVector<Condition, 4> conditions;
		collectConditions(statement.getPrecondition().front(), conditions);
		return conditions;
	}

	static std::string fieldName(size_t index)
	{
		constexpr llvm::StringLiteral names[] = { "first",	 "second", "third",
																							"fourth",	 "fifth",	 "sixth",
																							"seventh", "eighth", "ninth",
																							"tenth" };
		if (index < std::size(names))
			return names[index].str();
		return "validator_" + std::to_string(index + 1);
	}

	// ------------------------------------------------------ declarations

	void declareValidators(ActionFunction function, mlir::IRRewriter& rewriter)
	{
		llvm::SmallVector<llvm::SmallVector<ActionStatement, 2>> statements(
				function.getActions().size());
		for (auto [action, statement] : numberedActionStatements(function))
			statements[action].push_back(statement);

		rewriter.setInsertionPoint(function);
		llvm::SmallVector<mlir::Attribute> returnTypes;
		for (auto [action, all] :
				 llvm::zip_equal(function.getActions(), statements))
		{
			auto loc = all.front().getLoc();
			auto name = (function.getClassType().getName() +
									 snakeCaseToCamelCase(all.front().getName()) + "Validators")
											.str();

			// The statements of a frame with the same name share one class, whose
			// n-th field has the types of the n-th validator of each of them.
			llvm::SmallVector<Types, 2> fieldTypes;
			for (auto statement : all)
			{
				if (isSynthetic(statement))
					continue;
				size_t field = 0;
				for (auto condition : conditionsOf(statement))
				{
					if (not condition.validator)
						continue;
					if (field == fieldTypes.size())
						fieldTypes.push_back({ BoolType::get(function.getContext()) });
					addNew(
							fieldTypes[field++],
							{ decayCtxFrmType(condition.value.getType()) });
				}
			}

			Types classes;
			if (not fieldTypes.empty())
			{
				llvm::SmallVector<ClassFieldAttr, 2> fields;
				for (auto [index, types] : llvm::enumerate(fieldTypes))
					fields.push_back(ClassFieldAttr::get(
							fieldName(index),
							AlternativeType::get(function.getContext(), types, "")));
				classes.push_back(declareGeneratedClass(rewriter, loc, name, fields));
			}
			for (auto statement : all)
			{
				if (not isSynthetic(statement) and not fieldTypes.empty())
					statement->setAttr(ownClassAttr, mlir::TypeAttr::get(classes[0]));
				addNew(classes, validatorsOfStatement(statement));
			}

			if (classes.empty())
			{
				returnTypes.push_back(rewriter.getUnitAttr());
				continue;
			}

			mlir::Type returned = classes[0];
			if (classes.size() > 1)
				returned =
						declareGeneratedAlternative(rewriter, loc, "Any" + name, classes);
			returnTypes.push_back(mlir::TypeAttr::get(returned));

			llvm::SmallVector<llvm::StringRef> names({ "frame" });
			for (auto argument : all.front().getDeclaredNames())
				names.push_back(argument);
			declareGeneratedFunction(
					rewriter,
					loc,
					privateName(all.front().getName()),
					argumentTypes(action),
					names,
					returned);
		}
		function->setAttr(returnTypesAttr, rewriter.getArrayAttr(returnTypes));
	}

	void declareValidatorsOf(
			ActionFunction function,
			mlir::IRRewriter& rewriter,
			llvm::ArrayRef<mlir::Type> actionTypes,
			mlir::Type anyActionType,
			llvm::ArrayRef<Types> groups)
	{
		rewriter.setInsertionPoint(function);
		auto loc = function.getLoc();
		auto frame = function.getClassType().getName();

		const auto declare = [&](mlir::Type action, mlir::Type returned) {
			Types types({ action });
			llvm::SmallVector<llvm::StringRef> names({ "self" });
			addFrameInputs(function, types, names);
			declareGeneratedFunction(
					rewriter, loc, "validators_of", types, names, returned);
		};
		auto none = declareGeneratedClass(
				rewriter, loc, (frame + "NoValidators").str(), {});
		function->setAttr(noneAttr, mlir::TypeAttr::get(none));
		Types any({ none });
		for (auto [index, type] : llvm::enumerate(actionTypes))
		{
			auto returned = returnTypeOf(function, index);
			declare(type, returned ? returned : none);
			if (returned)
				addNew(any, { returned });
		}
		function->setAttr(
				anyValidatorsTypeAttr,
				mlir::TypeAttr::get(declareGeneratedAlternative(
						rewriter, loc, ("Any" + frame + "Validators").str(), any)));

		llvm::SmallVector<mlir::Type> members;
		for (auto [index, classes] : llvm::enumerate(groups))
		{
			Types all({ none });
			addNew(all, classes);
			members.push_back(AlternativeType::get(
					function.getContext(),
					all,
					(frame + "ValidatorGroup" + llvm::Twine(index)).str()));
		}
		auto resumption = declareGeneratedAlternative(
				rewriter, loc, ("Resumption" + frame + "Validators").str(), members);
		function->setAttr(resumptionAttr, mlir::TypeAttr::get(resumption));
		declare(anyActionType, resumption);
	}

	// ------------------------------------------------------------ bodies

	namespace
	{
		// a range of resume indexes, without the last
		using Points = std::pair<int64_t, int64_t>;

		class ValidatorsWriter
		{
			public:
			explicit ValidatorsWriter(ModuleBuilder& builder)
					: builder(builder), rewriter(builder.getRewriter()), ranges(builder)
			{
			}

			mlir::LogicalResult run(ActionFunction function)
			{
				action = function;
				frames = function.getFrameLists();
				llvm::SmallVector<llvm::SmallVector<ActionStatement, 2>> statements(
						function.getActions().size());
				for (auto [index, statement] : numberedActionStatements(function))
					statements[index].push_back(statement);

				for (auto [index, all] : llvm::enumerate(statements))
					if (returnTypeOf(function, index) and
							writePrivate(index, all).failed())
						return mlir::failure();
				if (function->hasAttr(resumptionAttr))
					writeValidatorsOf();
				return mlir::success();
			}

			// validator -> is_valid(validator, frame, contexts, arguments)
			mlir::LogicalResult resolve(ConditionOp condition)
			{
				auto statement = condition->getParentOfType<ActionStatement>();
				auto function = condition->getParentOfType<ActionFunction>();
				rewriter.setInsertionPoint(condition);
				llvm::SmallVector<mlir::Value> arguments({ condition.getValidator() });
				arguments.push_back(rewriter.create<CurrentFrameOp>(
						condition.getLoc(), function.getClassType()));
				for (mlir::Value argument :
						 statement.getPrecondition().front().getArguments())
				{
					auto type = decayCtxFrmType(argument.getType());
					if (type != argument.getType())
						argument = rewriter.create<StorageCast>(
								condition.getLoc(), type, argument);
					arguments.push_back(argument);
				}

				auto* call = builder.emitCall(
						condition, false, "is_valid", arguments, false, false);
				if (call == nullptr or call->getNumResults() != 1 or
						not mlir::isa<BoolType>(call->getResult(0).getType()))
				{
					llvm::SmallVector<std::string> types;
					for (auto argument : arguments)
						types.push_back(prettyType(argument.getType()));
					return logError(
							condition,
							"A condition of an action must be a Bool, or a type for which "
							"there is a function is_valid(" +
									llvm::join(types, ", ") + ") -> Bool");
				}
				// so that it is printed as it was written
				call->setAttr("validator_syntax", rewriter.getUnitAttr());
				rewriter.replaceOp(condition, call->getResults());
				return mlir::success();
			}

			private:
			ModuleBuilder& builder;
			mlir::IRRewriter& rewriter;
			ActionResumptions ranges;
			ActionFunction action;
			std::pair<ActionFrameContent, ActionFrameContent> frames;

			FunctionOp find(llvm::StringRef name, llvm::ArrayRef<mlir::Type> inputs)
			{
				for (auto candidate : builder.getSymbolTable().get(name))
					if (auto function = candidate.getDefiningOp<FunctionOp>();
							function and function.getFunctionType().getInputs() == inputs)
						return function;
				llvm_unreachable("a function of the validators was not declared");
			}

			mlir::Block* startBody(FunctionOp function)
			{
				return startGeneratedBlock(rewriter, function, function.getBody());
			}

			void writeIf(
					mlir::Location loc,
					llvm::function_ref<mlir::Value()> condition,
					llvm::function_ref<void()> then)
			{
				emitGeneratedIf(rewriter, loc, condition, then);
			}

			void writeReturn(
					mlir::Location loc,
					mlir::Type type,
					llvm::function_ref<mlir::Value()> value)
			{
				emitGeneratedReturn(rewriter, loc, type, value);
			}

			mlir::Value writeVariable(
					mlir::Location loc,
					llvm::StringRef name,
					mlir::Type type,
					llvm::function_ref<mlir::Value()> value)
			{
				auto variable = rewriter.create<DeclarationStatement>(loc, type, name);
				rewriter.createBlock(&variable.getBody());
				rewriter.create<Yield>(loc, mlir::ValueRange{ value() });
				rewriter.setInsertionPointAfter(variable);
				return variable;
			}

			// a new value of type, built by going through path, as in a member of
			// a group of ResumptionFrameValidators, and at last holding value
			mlir::Value wrap(
					mlir::Location loc,
					mlir::Value value,
					llvm::ArrayRef<mlir::Type> path)
			{
				for (auto type : path)
				{
					mlir::Value holder = rewriter.create<ConstructOp>(loc, type);
					rewriter.create<ImplicitAssignOp>(loc, holder, value);
					value = holder;
				}
				return value;
			}

			// Returns what call gives, which is a class or an alternative of
			// classes, as the last type of path. The first is an alternative with
			// some of those classes: when none is held, goes on without returning.
			void writeReturnConverted(
					mlir::Location loc,
					mlir::Type given,
					llvm::ArrayRef<mlir::Type> path,
					llvm::function_ref<mlir::Value()> call)
			{
				if (path.size() == 1 and given == path[0])
				{
					writeReturn(loc, given, call);
					return;
				}
				auto accepted = classesIn(path[0]);
				if (mlir::isa<ClassType>(given))
				{
					if (llvm::is_contained(accepted, given))
						writeReturn(
								loc, path.back(), [&]() { return wrap(loc, call(), path); });
					return;
				}
				auto found = writeVariable(loc, "found", given, call);
				for (auto type : classesIn(given))
				{
					if (not llvm::is_contained(accepted, type))
						continue;
					writeIf(
							loc,
							[&]() { return rewriter.create<IsOp>(loc, found, type); },
							[&]() {
								writeReturn(loc, path.back(), [&]() {
									return wrap(
											loc,
											rewriter.create<ValueUpcastOp>(loc, type, found),
											path);
								});
							});
				}
			}

			mlir::Value writeIsIn(
					mlir::Location loc, mlir::Value frame, llvm::ArrayRef<Points> points)
			{
				mlir::Value index = rewriter.create<MemberAccess>(loc, frame, 0);
				mlir::Value result;
				for (auto [begin, end] : points)
				{
					auto here = emitIsInRange(rewriter, loc, index, begin, end);
					result = result
											 ? mlir::Value(rewriter.create<OrOp>(loc, result, here))
											 : here;
				}
				return result;
			}

			// The points at which a frame waits for one of its actions. A frame
			// waiting on many children at once has one point for all of them.
			void addPoints(
					mlir::OpResult action,
					int64_t offset,
					llvm::SmallVectorImpl<Points>& points)
			{
				for (auto* op : builder.actionFunctionValueToActionStatement(action))
				{
					auto statement = mlir::cast<ActionStatement>(op);
					if (ranges.forwardsChild(statement))
					{
						addPoints(
								forwardedAction(statement),
								offset + ActionResumptions::childOffset(statement),
								points);
						continue;
					}
					auto begin = offset + statement.getResumptionPoint();
					points.push_back({ begin, begin + 1 });
				}
			}

			static void mergePoints(llvm::SmallVectorImpl<Points>& points)
			{
				llvm::sort(points);
				llvm::SmallVector<Points> merged;
				for (auto range : points)
				{
					if (not merged.empty() and range.first <= merged.back().second)
						merged.back().second = std::max(merged.back().second, range.second);
					else
						merged.push_back(range);
				}
				points.assign(merged.begin(), merged.end());
			}

			// The mapping from the values that a precondition of the action can use
			// to those of the function with that frame and those arguments. They
			// are read at the insertion point.
			mlir::LogicalResult mapValues(
					ActionStatement statement,
					mlir::Block& block,
					mlir::Block* body,
					mlir::IRMapping& mapping)
			{
				auto arguments = body->getArguments().drop_front();
				for (auto [from, to] : llvm::zip_equal(
								 statement.getPrecondition().front().getArguments(), arguments))
					mapping.map(from, to);

				auto result = block.walk([&](mlir::Operation* op) {
					for (auto value : op->getOperands())
						if (mapValue(statement, value, body, mapping).failed())
							return mlir::WalkResult::interrupt();
					return mlir::WalkResult::advance();
				});
				return mlir::failure(result.wasInterrupted());
			}

			mlir::LogicalResult mapValue(
					ActionStatement statement,
					mlir::Value value,
					mlir::Block* body,
					mlir::IRMapping& mapping)
			{
				if (mapping.contains(value) or
						not action->isAncestor(value.getParentRegion()->getParentOp()) or
						statement->isAncestor(value.getParentRegion()->getParentOp()))
					return mlir::success();

				if (mlir::isa<FrameType>(value.getType()))
				{
					mapping.map(
							value,
							rewriter.create<MemberAccess>(
									statement.getLoc(),
									body->getArgument(0),
									// the first field is the resume index
									frames.first.indexOf(value) + 1));
					return mlir::success();
				}
				if (mlir::isa<ContextType>(value.getType()))
				{
					auto name =
							frames.second.valueNamePairs[frames.second.indexOf(value)].second;
					for (auto [declared, argument] : llvm::zip(
									 statement.getDeclaredNames(),
									 body->getArguments().drop_front()))
						if (declared == name)
						{
							mapping.map(value, argument);
							return mlir::success();
						}
				}
				auto* definition = value.getDefiningOp();
				return logError(
						definition ? definition : action.getOperation(),
						"A variable used by a condition of an action must be declared as "
						"frm or ctx.");
			}

			// Copies the operations of block that come before its terminator, except
			// for skipped, at the insertion point.
			mlir::LogicalResult copy(
					ActionStatement statement,
					mlir::Block& block,
					llvm::ArrayRef<mlir::Operation*> skipped,
					mlir::Block* body,
					mlir::IRMapping& mapping)
			{
				if (mapValues(statement, block, body, mapping).failed())
					return mlir::failure();
				for (auto& op : block.without_terminator())
					if (not llvm::is_contained(skipped, &op))
						rewriter.clone(op, mapping);
				return mlir::success();
			}

			mlir::LogicalResult writePrivate(
					size_t index, llvm::ArrayRef<ActionStatement> statements)
			{
				auto value = action.getActions()[index];
				auto returned = returnTypeOf(action, index);
				auto name = ActionStatement(statements.front()).getName();
				auto function = find(privateName(name), argumentTypes(value));
				auto loc = function.getLoc();
				auto* body = startBody(function);
				for (auto statement : statements)
				{
					if (validatorsOfStatement(statement).empty())
						continue;
					mlir::LogicalResult written = mlir::success();
					writeIf(
							loc,
							[&]() {
								auto range = ranges.range(statement);
								return writeIsIn(
										loc,
										body->getArgument(0),
										{ Points(range.begin, range.end) });
							},
							[&]() {
								written = isSynthetic(statement)
															? writeForwarded(statement, returned, body)
															: writeOwn(statement, returned, body);
							});
					if (written.failed())
						return mlir::failure();
				}
				writeReturn(loc, returned, [&]() {
					return rewriter.create<ConstructOp>(loc, returned);
				});
				return mlir::success();
			}

			// return _validators_action(child, forwarded..., arguments...)
			mlir::LogicalResult writeForwarded(
					ActionStatement statement, mlir::Type returned, mlir::Block* body)
			{
				auto loc = statement.getLoc();
				auto can = forwardedCall(statement);
				auto child = forwardedAction(statement);
				auto given = returnTypeOf(child);
				auto callee =
						find(privateName(statement.getName()), argumentTypes(child));
				auto& block = statement.getPrecondition().front();
				llvm::SmallVector<mlir::Operation*, 2> skipped(
						{ can, can.getCallee().getDefiningOp() });
				mlir::LogicalResult result = mlir::success();
				const auto copyArguments = [&](mlir::IRMapping& mapping) {
					if (copy(statement, block, skipped, body, mapping).failed())
						result = mlir::failure();
				};

				const auto writeCall = [&]() {
					writeReturnConverted(loc, given, { returned }, [&]() -> mlir::Value {
						mlir::IRMapping mapping;
						copyArguments(mapping);
						llvm::SmallVector<mlir::Value> arguments;
						for (auto argument : can.getArgs())
							arguments.push_back(mapping.lookupOrDefault(argument));
						return rewriter
								.create<CallOp>(loc, callee.getResult(), false, arguments)
								.getResult(0);
					});
				};

				if (ranges.forwardsChild(statement))
				{
					writeCall();
					return result;
				}

				// Many children wait here, or the only one has a single action:
				// another of them can offer an action with this name later.
				llvm::SmallVector<Points> points;
				addPoints(child, 0, points);
				mergePoints(points);
				writeIf(
						loc,
						[&]() {
							mlir::IRMapping mapping;
							copyArguments(mapping);
							return writeIsIn(
									loc, mapping.lookupOrDefault(can.getArgs().front()), points);
						},
						writeCall);
				return result;
			}

			// The conditions before the first validator guard all of them, since
			// building one may need what they check. Those after it are checked by
			// can.
			mlir::LogicalResult writeOwn(
					ActionStatement statement, mlir::Type returned, mlir::Block* body)
			{
				auto conditions = conditionsOf(statement);
				if (llvm::none_of(conditions, [](const Condition& condition) {
							return condition.validator != nullptr;
						}))
					return mlir::success();
				return writeConditions(statement, conditions, returned, body);
			}

			mlir::LogicalResult writeConditions(
					ActionStatement statement,
					llvm::ArrayRef<Condition> conditions,
					mlir::Type returned,
					mlir::Block* body)
			{
				mlir::LogicalResult result = mlir::success();
				if (not conditions.front().validator)
				{
					auto condition = conditions.front();
					writeIf(
							condition.value.getLoc(),
							[&]() {
								mlir::IRMapping mapping;
								result = copy(statement, *condition.block, {}, body, mapping);
								return mapping.lookupOrDefault(condition.value);
							},
							[&]() {
								if (result.succeeded())
									result = writeConditions(
											statement, conditions.drop_front(), returned, body);
							});
					return result;
				}

				auto loc = statement.getLoc();
				auto own = validatorsOfStatement(statement).front();
				auto set = writeVariable(loc, "validators", own, [&]() {
					return rewriter.create<ConstructOp>(loc, own);
				});
				size_t field = 0;
				for (const auto& condition : conditions)
				{
					if (not condition.validator)
						continue;
					auto expression =
							rewriter.create<ExpressionStatement>(condition.value.getLoc());
					rewriter.createBlock(&expression.getBody());
					mlir::IRMapping mapping;
					if (copy(
									statement,
									*condition.block,
									{ condition.validator },
									body,
									mapping)
									.failed())
						return mlir::failure();
					auto member = rewriter.create<MemberAccess>(loc, set, field++);
					rewriter.create<ImplicitAssignOp>(
							loc, member, mapping.lookupOrDefault(condition.value));
					rewriter.create<Yield>(loc);
					rewriter.setInsertionPointAfter(expression);
				}
				writeReturnConverted(
						loc, own, { returned }, [&]() -> mlir::Value { return set; });
				return result;
			}

			// the bodies of validators_of
			void writeValidatorsOf()
			{
				auto loc = action.getLoc();
				auto any = mlir::cast<AlternativeType>(
						action->getAttrOfType<mlir::TypeAttr>(anyActionTypeAttr)
								.getValue());
				auto groups = mlir::cast<AlternativeType>(
						action->getAttrOfType<mlir::TypeAttr>(resumptionTypeAttr)
								.getValue());
				auto resumption = mlir::cast<AlternativeType>(
						action->getAttrOfType<mlir::TypeAttr>(resumptionAttr).getValue());

				auto none = action->getAttrOfType<mlir::TypeAttr>(noneAttr).getValue();

				// the functions of the actions with validators
				llvm::DenseMap<mlir::Type, FunctionOp> functions;
				for (auto [index, type] : llvm::enumerate(any.getUnderlying()))
				{
					auto value = action.getActions()[index];
					auto returned = returnTypeOf(action, index);
					auto function = findValidatorsOf(type);
					auto* body = startBody(function);
					if (not returned)
					{
						writeReturn(loc, none, [&]() {
							return rewriter.create<ConstructOp>(loc, none);
						});
						continue;
					}
					functions[type] = function;
					auto name =
							mlir::cast<ActionStatement>(
									builder.actionFunctionValueToActionStatement(value).front())
									.getName();
					auto callee = find(privateName(name), argumentTypes(value));
					writeReturn(loc, returned, [&]() -> mlir::Value {
						llvm::SmallVector<mlir::Value> arguments(
								body->getArguments().drop_front());
						auto fields = mlir::cast<ClassType>(type).getMembers().size();
						for (size_t field = 0; field != fields; field++)
							arguments.push_back(rewriter.create<MemberAccess>(
									loc, body->getArgument(0), field));
						return rewriter
								.create<CallOp>(loc, callee.getResult(), false, arguments)
								.getResult(0);
					});
				}

				auto intType = IntegerType::getInt64(action.getContext());
				auto groupOf = find("resumption_group", { groups, intType });
				auto* body = startBody(findValidatorsOf(any));
				auto current =
						writeVariable(loc, "group", intType, [&]() -> mlir::Value {
							mlir::Value which = rewriter.create<ConstructOp>(loc, groups);
							mlir::Value index =
									rewriter.create<MemberAccess>(loc, body->getArgument(1), 0);
							return rewriter
									.create<CallOp>(
											loc,
											groupOf.getResult(),
											false,
											mlir::ValueRange{ which, index })
									.getResult(0);
						});
				for (auto [index, group] : llvm::enumerate(groups.getUnderlying()))
				{
					auto members = mlir::cast<AlternativeType>(group).getUnderlying();
					auto validators = resumption.getUnderlying()[index];
					writeIf(
							loc,
							[&]() -> mlir::Value {
								auto number =
										rewriter.create<Constant>(loc, static_cast<int64_t>(index));
								return rewriter.create<EqualOp>(loc, current, number);
							},
							[&]() {
								for (auto type : members)
								{
									if (not functions.contains(type))
										continue;
									writeIf(
											loc,
											[&]() {
												return rewriter.create<IsOp>(
														loc, body->getArgument(0), type);
											},
											[&]() {
												writeGroupMember(
														loc,
														body,
														type,
														functions[type],
														validators,
														resumption);
											});
								}
								// each group begins with the class of no validators
								writeReturn(loc, resumption, [&]() {
									mlir::Value value =
											rewriter.create<ConstructOp>(loc, validators);
									return wrap(loc, value, { resumption });
								});
							});
				}
				writeReturn(loc, resumption, [&]() {
					return rewriter.create<ConstructOp>(loc, resumption);
				});
			}

			void writeGroupMember(
					mlir::Location loc,
					mlir::Block* body,
					mlir::Type type,
					FunctionOp function,
					mlir::Type group,
					mlir::Type resumption)
			{
				writeReturnConverted(
						loc,
						function.getFunctionType().getResult(0),
						{ group, resumption },
						[&]() {
							llvm::SmallVector<mlir::Value> arguments(body->getArguments());
							arguments[0] =
									rewriter.create<ValueUpcastOp>(loc, type, arguments[0]);
							return rewriter
									.create<CallOp>(loc, function.getResult(), false, arguments)
									.getResult(0);
						});
			}

			FunctionOp findValidatorsOf(mlir::Type actionType)
			{
				Types inputs({ actionType });
				llvm::SmallVector<llvm::StringRef> names;
				addFrameInputs(action, inputs, names);
				return find("validators_of", inputs);
			}
		};
	}	 // namespace

	mlir::LogicalResult defineValidators(mlir::ModuleOp module)
	{
		ModuleBuilder builder(module);
		ValidatorsWriter writer(builder);
		llvm::SmallVector<ActionFunction> functions(
				module.getOps<ActionFunction>());
		for (auto function : functions)
			if (writer.run(function).failed())
				return mlir::failure();

		llvm::SmallVector<ConditionOp> conditions;
		for (auto function : functions)
		{
			function.walk([&](ConditionOp op) { conditions.push_back(op); });
			function.walk([](ActionStatement op) { op->removeAttr(ownClassAttr); });
			function->removeAttr(returnTypesAttr);
			function->removeAttr(noneAttr);
			function->removeAttr(resumptionAttr);
		}
		for (auto condition : conditions)
			if (writer.resolve(condition).failed())
				return mlir::failure();
		return mlir::success();
	}
}	 // namespace mlir::rlc
