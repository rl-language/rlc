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

// Runs action functions while a type checked program is interpreted.
//
// The type checker guarantees that nothing but the frame lives from one
// action statement to the next: locals used across them must be frm
// variables, actions cannot be in for loops and subactions are already
// expanded into actions statements that forward to the child frame. So the
// frame is the whole state of an action, and copying it copies the action.
//
// An action starts by building its frame, with every field initialized, and
// running its body until it reaches an action statement. There it stores
// in resume_index the index ActionResumptions gives, as the compiled code
// does, and stops. Calling one of its actions selects the statement that
// index designates, binds the arguments of the call to the results of the
// statement and runs the body from the statement onward: the rest of its
// block, then what follows each enclosing statement, where an enclosing
// while loop tests its condition again. The body ending, or a return,
// stores the done index.

#include "ActionResumptions.hpp"
#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/SetVector.h"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Lifecycle.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/SymbolTable.h"

using namespace mlir::rlc;

namespace
{
	// what the interpreter derives once from an action function
	struct ActionInfo
	{
		// the field of the frame that each value of frame type stands for:
		// frm arguments, frm variables and frm arguments of actions
		llvm::DenseMap<mlir::Value, unsigned> fields;
		// for each distinct action, its statements, in the order in which
		// compiled code tests whether the frame waits at them
		llvm::SmallVector<llvm::SmallVector<ActionStatement, 2>, 4> statements;
		// the context parameters of the body and the context results of the
		// statements, each with the position of the context argument of a call
		// it stands for
		llvm::SmallVector<std::pair<mlir::Value, unsigned>, 4> contexts;
	};

	struct ActionState
	{
		explicit ActionState(mlir::ModuleOp module)
				: module(module), resumptions([module](mlir::Type type) mutable {
						for (auto action : module.getOps<ActionFunction>())
							if (action.getClassType() == type)
								return action;
						return ActionFunction();
					})
		{
		}

		const ActionInfo& infoOf(ActionFunction action, ModuleBuilder& builder)
		{
			auto [entry, created] = actions.try_emplace(action.getOperation());
			if (not created)
				return entry->second;
			auto& info = entry->second;
			auto frames = action.getFrameLists();
			// the first field is resume_index
			for (auto [index, pair] : llvm::enumerate(frames.first.valueNamePairs))
				info.fields[pair.first] = index + 1;
			// context arguments come first, in the body and in each statement
			auto collectContexts = [&](mlir::ValueRange values) {
				for (auto [index, value] : llvm::enumerate(values))
					if (mlir::isa<ContextType>(value.getType()))
						info.contexts.emplace_back(value, index);
			};
			collectContexts(action.getBody().front().getArguments());
			action.walk([&](ActionStatement statement) {
				collectContexts(statement.getResults());
			});
			for (auto result : action.getActions())
			{
				auto& statements = info.statements.emplace_back();
				for (auto* statement :
						 builder.actionFunctionValueToActionStatement(result))
					statements.push_back(mlir::cast<ActionStatement>(statement));
			}
			return info;
		}

		mlir::ModuleOp module;
		ActionResumptions resumptions;
		llvm::DenseMap<mlir::Operation*, ActionInfo> actions;
	};

	ActionState& stateOf(CtSession& session, mlir::ModuleOp module)
	{
		auto state = std::static_pointer_cast<ActionState>(session.actionState);
		if (state == nullptr or state->module != module)
		{
			state = std::make_shared<ActionState>(module);
			session.actionState = state;
		}
		return *state;
	}

	mlir::FailureOr<CtComposite*> frameOf(CtValue* frame, mlir::Location location)
	{
		auto* composite = frame != nullptr ? frame->getComposite() : nullptr;
		// a frame held in an alternative of frames is its active member, whose
		// resume_index compiled code finds at the start of the alternative
		while (composite != nullptr and
					 mlir::isa<AlternativeType>(composite->type) and
					 composite->active < static_cast<int64_t>(composite->fields.size()))
			composite = composite->fields[composite->active].getComposite();
		if (composite == nullptr or composite->fields.empty() or
				composite->fields.front().getKind() != CtValue::Kind::integer)
			return mlir::emitError(location)
						 << "this action is used before it is initialized";
		return composite;
	}

	mlir::FailureOr<int64_t> resumeIndexOf(
			CtValue* frame, mlir::Location location)
	{
		auto composite = frameOf(frame, location);
		if (mlir::failed(composite))
			return mlir::failure();
		return (*composite)->fields.front().getInt();
	}

	void storeResumeIndex(CtValue* frame, int64_t index)
	{
		frame->getComposite()->fields.front() = CtValue::integer(index, 64);
	}

	// makes the values of frame type in the body of action stand for the
	// fields of frame
	void bindFrame(
			CompileTimeEvaluator& evaluator, const ActionInfo& info, CtValue* frame)
	{
		evaluator.setActionFrame(frame);
		for (auto [value, field] : info.fields)
			evaluator.bind(value, &frame->getComposite()->fields[field]);
	}

	// Shows the action in the calls that led to an error, as a function.
	class ActionCall
	{
		public:
		ActionCall(
				CtSession& session, ActionFunction action, mlir::Location location)
				: session(session)
		{
			session.callStack.push_back({ action, location, nullptr });
		}
		~ActionCall() { session.callStack.pop_back(); }
		ActionCall(const ActionCall&) = delete;
		ActionCall& operator=(const ActionCall&) = delete;

		private:
		CtSession& session;
	};

	// whether the values region yields are all true; a region yielding
	// nothing holds
	mlir::FailureOr<bool> allTrue(
			CompileTimeEvaluator& evaluator, mlir::Region& region)
	{
		if (region.empty())
			return true;
		auto values = evaluator.runExpressions(region);
		if (mlir::failed(values))
			return mlir::failure();
		for (auto value : *values)
		{
			auto holds = evaluator.getBool(value);
			if (mlir::failed(holds))
				return mlir::failure();
			if (not *holds)
				return false;
		}
		return true;
	}

	// Context arguments come first in every action of a coroutine and the
	// compiled code keeps no copy of them: each call passes them again, and
	// the context parameters of the body and the context results of every
	// statement refer to the ones of the current call.
	void bindContexts(
			CompileTimeEvaluator& evaluator,
			const ActionInfo& info,
			llvm::ArrayRef<CtValue*> arguments)
	{
		for (auto [value, index] : info.contexts)
			if (index < arguments.size())
				evaluator.bind(value, arguments[index]);
	}

	// whether the precondition written on statement holds for the arguments
	// of a call, the frame excluded
	mlir::FailureOr<bool> statementPreconditionHolds(
			mlir::ModuleOp module,
			ActionFunction action,
			const ActionInfo& info,
			ActionStatement statement,
			CtValue* frame,
			llvm::ArrayRef<CtValue*> arguments,
			mlir::Location location)
	{
		auto& region = statement.getPrecondition();
		if (region.empty())
			return true;
		CompileTimeEvaluator evaluator(module, action, {}, location);
		bindFrame(evaluator, info, frame);
		bindContexts(evaluator, info, arguments);
		for (auto [parameter, argument] :
				 llvm::zip(region.front().getArguments(), arguments))
			evaluator.bind(parameter, argument);
		return allTrue(evaluator, region);
	}

	// Continues the body of the action from op, which has just run: runs the
	// rest of its block, then what follows each statement containing it,
	// until the action ends, returns or reaches another action statement.
	mlir::LogicalResult continueAfter(
			CompileTimeEvaluator& evaluator, mlir::Operation* op)
	{
		while (true)
		{
			auto* block = op->getBlock();
			if (mlir::failed(
							evaluator.runBlockFrom(*block, std::next(op->getIterator()))))
				return mlir::failure();
			if (evaluator.hasReturned())
				return mlir::success();

			auto* parent = block->getParentOp();
			if (mlir::isa<ActionFunction>(parent))
				return mlir::success();
			if (auto loop = mlir::dyn_cast<WhileStatement>(parent))
			{
				// the body ended: the loop tests its condition again, unless a
				// break left it
				assert(block->getParent() == &loop.getBody());
				if (evaluator.takeJump() != CompileTimeEvaluator::Jump::breakLoop and
						mlir::failed(evaluator.runOperation(*loop)))
					return mlir::failure();
				if (evaluator.hasReturned())
					return mlir::success();
			}
			else if (not mlir::isa<
									 IfStatement,
									 ActionsStatement,
									 SubActionInfo,
									 StatementList>(parent))
				return mlir::emitError(parent->getLoc())
							 << "internal error: an action cannot resume inside "
							 << parent->getName().getStringRef();
			op = parent;
		}
	}

	// Stores the done index once the body has ended or returned. Leaves the
	// index stored at the action statement the body stopped at.
	void finishRun(CompileTimeEvaluator& evaluator, CtValue* frame)
	{
		if (not evaluator.isSuspended())
			storeResumeIndex(frame, ActionResumptions::doneIndex);
	}

	mlir::FailureOr<CtValue> startAction(
			mlir::ModuleOp module,
			CtSession& session,
			ActionFunction action,
			const ActionInfo& info,
			llvm::ArrayRef<CtValue*> arguments,
			mlir::Location location)
	{
		ActionCall call(session, action, location);
		// the arguments that are not frm stay references to the caller's
		CompileTimeEvaluator evaluator(module, action, arguments, location);
		auto* frame = evaluator.newSlot();
		if (mlir::failed(initializeValue(
						evaluator, frame, action.getClassType(), action.getLoc())))
			return mlir::failure();
		storeResumeIndex(frame, ActionResumptions::entryIndex);
		bindFrame(evaluator, info, frame);
		// frm arguments are copied into the frame
		for (auto [parameter, argument] :
				 llvm::zip(action.getBody().front().getArguments(), arguments))
		{
			auto frameType = mlir::dyn_cast<FrameType>(parameter.getType());
			if (not frameType)
				continue;
			auto type = frameType.getUnderlying();
			if (mlir::failed(assignValue(
							evaluator,
							evaluator.lookUpSlot(parameter),
							type,
							argument,
							type,
							location)))
				return mlir::failure();
		}

		if (mlir::failed(evaluator.runRegion(action.getBody())))
			return mlir::failure();
		finishRun(evaluator, frame);
		return std::move(*frame);
	}

	mlir::LogicalResult resumeAction(
			mlir::ModuleOp module,
			CtSession& session,
			ActionFunction action,
			const ActionInfo& info,
			ActionStatement statement,
			CtValue* frame,
			llvm::ArrayRef<CtValue*> arguments,
			mlir::Location location)
	{
		ActionCall call(session, action, location);
		CompileTimeEvaluator evaluator(module, action, {}, location);
		bindFrame(evaluator, info, frame);
		bindContexts(evaluator, info, arguments);
		// the arguments of the call become the results of the statement: frm
		// ones are copied into the frame, the others reference the caller's
		for (auto [result, argument] : llvm::zip(statement.getResults(), arguments))
		{
			auto frameType = mlir::dyn_cast<FrameType>(result.getType());
			if (not frameType)
			{
				evaluator.bind(result, argument);
				continue;
			}
			auto type = frameType.getUnderlying();
			if (mlir::failed(assignValue(
							evaluator,
							evaluator.lookUpSlot(result),
							type,
							argument,
							type,
							location)))
				return mlir::failure();
		}

		if (mlir::failed(continueAfter(evaluator, statement)))
			return mlir::failure();
		finishRun(evaluator, frame);
		return mlir::success();
	}

	// the slot of the frame of the child that statement, a site created by
	// the expansion of a subaction, forwards to. The precondition of the
	// statement computes it, as can child.action(...): only the operations
	// computing the receiver run, as LowerActionPass reproduces them.
	mlir::FailureOr<CtValue*> forwardedFrame(
			CompileTimeEvaluator& evaluator, ActionStatement statement)
	{
		// subaction* tests the child in the condition of its loop, which has
		// just run: the receiver is the frame it tested, so that the receiver
		// is computed once per iteration
		if (auto group = mlir::dyn_cast<ActionsStatement>(statement->getParentOp()))
			if (auto loop = mlir::dyn_cast<WhileStatement>(group->getParentOp()))
				for (auto done : loop.getCondition().getOps<IsDoneOp>())
					if (auto* slot = evaluator.lookUpSlot(done.getCoroFrame()))
						return slot;

		auto receiver = ActionResumptions::receiver(statement);
		auto& block = statement.getPrecondition().front();
		llvm::SetVector<mlir::Value> needed;
		needed.insert(receiver);
		llvm::SmallVector<mlir::Operation*, 4> slice;
		for (auto& op : llvm::reverse(block))
		{
			if (not llvm::any_of(op.getResults(), [&](mlir::Value result) {
						return needed.contains(result);
					}))
				continue;
			slice.push_back(&op);
			needed.insert(op.operand_begin(), op.operand_end());
		}
		for (auto* op : llvm::reverse(slice))
			if (mlir::failed(evaluator.runOperation(*op)))
				return mlir::failure();
		return evaluator.getSlot(receiver);
	}
}	 // namespace

mlir::FailureOr<bool> mlir::rlc::isActionDone(
		CtValue* frame, mlir::Location location)
{
	auto index = resumeIndexOf(frame, location);
	if (mlir::failed(index))
		return mlir::failure();
	return *index == ActionResumptions::doneIndex;
}

mlir::FailureOr<CtValue> mlir::rlc::callActionMember(
		mlir::ModuleOp module,
		const CtValue& callee,
		llvm::ArrayRef<CtValue*> arguments,
		mlir::Location callLocation)
{
	CtSessionScope scope;
	auto& session = scope.get();
	if (static_cast<int64_t>(session.callStack.size()) >= session.maxCallDepth)
		return mlir::emitError(callLocation)
					 << "exceeded the maximum depth of " << session.maxCallDepth
					 << " nested calls";

	auto action = mlir::cast<ActionFunction>(callee.getFunction());
	auto& state = stateOf(session, module);
	const auto& info = state.infoOf(action, session.getBuilder(module));
	auto member = callee.getActionMember();
	auto abort = [&](llvm::StringRef name) {
		return reportAbort(
				action.getLoc(),
				("function " + name + " called without respecting precondition.").str(),
				session);
	};

	if (member == CtValue::actionIsDone)
	{
		if (callee.isPrecondition())
			return CtValue::boolean(true);
		auto done = isActionDone(arguments.front(), callLocation);
		if (mlir::failed(done))
			return mlir::failure();
		return CtValue::boolean(*done);
	}

	if (member == CtValue::actionStart)
	{
		CompileTimeEvaluator precondition(module, action, {}, callLocation);
		auto& region = action.getPrecondition();
		if (not region.empty())
			for (auto [parameter, argument] :
					 llvm::zip(region.front().getArguments(), arguments))
				precondition.bind(parameter, argument);
		auto holds = allTrue(precondition, region);
		if (mlir::failed(holds))
			return mlir::failure();
		if (callee.isPrecondition())
			return CtValue::boolean(*holds);
		if (not *holds)
			return abort(action.getUnmangledName());
		return startAction(module, session, action, info, arguments, callLocation);
	}

	// an action: the frame, then the arguments of the call
	auto* frame = arguments.front();
	auto rest = arguments.drop_front();
	auto index = resumeIndexOf(frame, callLocation);
	if (mlir::failed(index))
		return mlir::failure();
	const auto& statements = info.statements[member];

	// the call is valid when the frame waits at one of the statements and
	// the precondition written there holds
	bool allowed = false;
	for (auto statement : statements)
	{
		if (not state.resumptions.range(statement).contains(*index))
			continue;
		auto holds = statementPreconditionHolds(
				module, action, info, statement, frame, rest, callLocation);
		if (mlir::failed(holds))
			return mlir::failure();
		if (*holds)
		{
			allowed = true;
			break;
		}
	}
	if (callee.isPrecondition())
		return CtValue::boolean(allowed);
	if (not allowed)
	{
		auto first = statements.front();
		return abort(first.getName());
	}

	// as in compiled code, the first statement waiting at the index runs
	for (auto statement : statements)
	{
		if (not state.resumptions.range(statement).contains(*index))
			continue;
		if (mlir::failed(resumeAction(
						module,
						session,
						action,
						info,
						statement,
						frame,
						rest,
						callLocation)))
			return mlir::failure();
		return CtValue();
	}
	llvm_unreachable("an allowed action has a waiting statement");
}

mlir::LogicalResult mlir::rlc::suspendAction(
		mlir::Operation* op, CompileTimeEvaluator& evaluator)
{
	auto* frame = evaluator.getActionFrame();
	if (frame == nullptr)
		return mlir::emitError(op->getLoc())
					 << "internal error: an action statement outside of an action";
	ActionStatement statement = mlir::dyn_cast<ActionStatement>(op);
	if (auto group = mlir::dyn_cast<ActionsStatement>(op))
		statement =
				*group.getActions().front().front().getOps<ActionStatement>().begin();

	// the action may never resume, so the values that do not live in the
	// frame end here
	if (mlir::failed(evaluator.endLifetimes(op)))
		return mlir::failure();

	auto& state = stateOf(evaluator.getSession(), evaluator.getModule());
	std::optional<int64_t> childIndex;
	if (state.resumptions.forwardsChild(statement))
	{
		auto child = forwardedFrame(evaluator, statement);
		if (mlir::failed(child))
			return mlir::failure();
		auto index = resumeIndexOf(*child, op->getLoc());
		if (mlir::failed(index))
			return mlir::failure();
		childIndex = *index;
	}
	storeResumeIndex(
			frame, state.resumptions.indexToStore(statement, childIndex));
	evaluator.setSuspended();
	return mlir::success();
}

mlir::LogicalResult mlir::rlc::declareFrameVariable(
		DeclarationStatement declaration,
		CtValue* temporary,
		CompileTimeEvaluator& evaluator)
{
	auto* field = evaluator.lookUpSlot(declaration.getResult());
	if (field == nullptr or evaluator.getActionFrame() == nullptr)
		return mlir::emitError(declaration.getLoc())
					 << "internal error: a frm variable outside of an action";
	// as compiled code, assigns the value to the field, which the frame
	// initialized, then destroys the value
	auto type =
			mlir::cast<FrameType>(declaration.getResult().getType()).getUnderlying();
	if (mlir::failed(assignValue(
					evaluator, field, type, temporary, type, declaration.getLoc())))
		return mlir::failure();
	return destroyValue(evaluator, temporary, type, declaration.getLoc());
}
