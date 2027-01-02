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
#include "rlc/dialect/ActionLiveness.hpp"

#include "mlir/Analysis/DataFlow/ConstantPropagationAnalysis.h"
#include "mlir/Analysis/DataFlow/DeadCodeAnalysis.h"
#include "mlir/Analysis/DataFlow/DenseAnalysis.h"
#include "mlir/Pass/Pass.h"

namespace mlir::rlc
{
	// What depends on the parameters of a template is still a subaction.
	static bool suspends(mlir::Operation* op)
	{
		return mlir::isa<ActionStatement, SubActionStatement>(op);
	}

	namespace detail
	{
		class ActionValueLivenessLattice
				: public mlir::dataflow::AbstractDenseLattice
		{
			public:
			MLIR_DEFINE_EXPLICIT_INTERNAL_INLINE_TYPE_ID(ActionValueLivenessLattice);
			using dataflow::AbstractDenseLattice::AbstractDenseLattice;

			mlir::ChangeResult meet(
					const mlir::dataflow::AbstractDenseLattice& val) override
			{
				assert(false);
				return mlir::ChangeResult::NoChange;
			}

			mlir::ChangeResult join(
					const mlir::dataflow::AbstractDenseLattice& val) override
			{
				const auto& r = *static_cast<const ActionValueLivenessLattice*>(&val);

				bool changed = false;
				for (auto entry : r.content)
				{
					if (content.contains(entry))
						continue;
					changed = true;
					content.insert(entry);
				}

				if (changed)
					return mlir::ChangeResult::Change;
				return mlir::ChangeResult::NoChange;
			}

			void print(llvm::raw_ostream& os) const override
			{
				os << "VAL = [";
				for (auto value : content)
					value.dump();
				os << "]\n";
			}

			mlir::ChangeResult joinAndMark(
					const ActionValueLivenessLattice& after,
					llvm::ArrayRef<mlir::Value> justUsed,
					llvm::ArrayRef<mlir::Value> justDefined)
			{
				bool changed = false;
				for (auto entry : after.content)
					if (not llvm::is_contained(justDefined, entry) and
							content.insert(entry).second)
						changed = true;
				for (auto used : justUsed)
					if (content.insert(used).second)
						changed = true;
				for (auto defined : justDefined)
					if (content.erase(defined))
						changed = true;
				if (changed)
					return mlir::ChangeResult::Change;

				return mlir::ChangeResult::NoChange;
			}

			bool isAlive(mlir::Value val) { return content.contains(val); }

			private:
			mlir::ProgramPoint point;
			llvm::DenseSet<mlir::Value> content;
		};

		class ActionValueLivenessAnalysis
				: public mlir::dataflow::DenseBackwardDataFlowAnalysis<
							ActionValueLivenessLattice>
		{
			public:
			using mlir::dataflow::DenseBackwardDataFlowAnalysis<
					ActionValueLivenessLattice>::DenseBackwardDataFlowAnalysis;

			// the values whose liveness is computed, the others are ignored
			void setTracked(const llvm::DenseSet<mlir::Value>* values)
			{
				tracked = values;
			}

			private:
			const llvm::DenseSet<mlir::Value>* tracked = nullptr;

			llvm::SmallVector<mlir::Value, 2> onlyTracked(mlir::ValueRange values)
			{
				llvm::SmallVector<mlir::Value, 2> out;
				for (auto value : values)
					if (tracked->contains(value))
						out.push_back(value);
				return out;
			}

			llvm::SmallVector<mlir::Value, 2> getJustUsed(mlir::Operation* op)
			{
				return onlyTracked(op->getOperands());
			}

			llvm::SmallVector<mlir::Value, 2> getJustDefined(mlir::Operation* op)
			{
				return onlyTracked(op->getResults());
			}

			mlir::LogicalResult visitOperation(
					mlir::Operation* op,
					const ActionValueLivenessLattice& after,
					ActionValueLivenessLattice* before) override
			{
				propagateIfChanged(
						before,
						before->joinAndMark(after, getJustUsed(op), getJustDefined(op)));
				return mlir::success();
			}

			void visitCallControlFlowTransfer(
					CallOpInterface call,
					mlir::dataflow::CallControlFlowAction action,
					const ActionValueLivenessLattice& after,
					ActionValueLivenessLattice* before) final
			{
				propagateIfChanged(
						before,
						before->joinAndMark(
								after, getJustUsed(call), getJustDefined(call)));
			}

			void visitRegionBranchControlFlowTransfer(
					mlir::RegionBranchOpInterface branch,
					RegionBranchPoint regionFrom,
					RegionSuccessor regionTo,
					const ActionValueLivenessLattice& after,
					ActionValueLivenessLattice* before) override
			{
				bool changed = false;
				if (regionTo.isOperation())
				{
					if (before->joinAndMark(after, {}, getJustDefined(branch)) ==
							mlir::ChangeResult::Change)
						changed = true;
				}

				if (regionFrom.isParent())
				{
					if (before->joinAndMark(after, getJustUsed(branch), {}) ==
							mlir::ChangeResult::Change)
						changed = true;
				}

				if (not regionFrom.isParent() and regionTo.isRegion())
				{
					if (before->join(after) == mlir::ChangeResult::Change)
						changed = true;
				}
				propagateIfChanged(
						before,
						changed ? mlir::ChangeResult::Change
										: mlir::ChangeResult::NoChange);
			}

			void setToExitState(ActionValueLivenessLattice* lattice) override {}

			public:
			bool isDeadAfter(mlir::Value val, mlir::Operation* op)
			{
				assert(op != nullptr);
				// the precondition of action statements are evaluated after the
				// suspension, but they get inserted in the before lattice because you
				// cannot write if your output
				if (suspends(op))
				{
					auto* lattice = getLattice(LatticeAnchor(getProgramPointBefore(op)));
					return not lattice->isAlive(val);
				}
				auto* lattice = getLattice(LatticeAnchor(getProgramPointAfter(op)));
				return not lattice->isAlive(val);
			}
		};

		class ActionLiveness
		{
			public:
			ActionLiveness(
					mlir::rlc::ActionFunction action,
					const llvm::DenseSet<mlir::Value>& tracked)
					: entry(action), config()
			{
				config.setInterprocedural(false);
				solver = std::make_unique<DataFlowSolver>(config);
				solver->load<mlir::dataflow::DeadCodeAnalysis>();
				solver->load<mlir::dataflow::SparseConstantPropagation>();
				analysis = solver->load<ActionValueLivenessAnalysis>(symbolTable);
				analysis->setTracked(&tracked);
				auto res = solver->initializeAndRun(action);
			}

			bool isDeadAfter(
					mlir::rlc::ActionStatement toCheck,
					mlir::rlc::ActionStatement after) const
			{
				for (auto res : toCheck.getResults())
				{
					if (not analysis->isDeadAfter(res, after))
						return false;
				}
				return true;
			}

			bool isDeadAfter(
					mlir::rlc::DeclarationStatement statement,
					mlir::rlc::ActionStatement after) const
			{
				return analysis->isDeadAfter(statement.getResult(), after);
			}

			bool isUsedAcrossActions(mlir::rlc::ActionFunction fun, mlir::Value val)
			{
				bool isUsedAcrossActions = false;
				fun.walk([&](mlir::Operation* subAction) {
					if (not suspends(subAction))
						return;
					// the action defining the value is allowed have uses after it, of
					// course
					if (val.getDefiningOp() == subAction)
						return;

					if (not analysis->isDeadAfter(val, subAction))
						isUsedAcrossActions = true;
				});

				return isUsedAcrossActions;
			}

			private:
			mlir::SymbolTableCollection symbolTable;
			mlir::rlc::ActionFunction entry;
			DataFlowConfig config;
			std::unique_ptr<DataFlowSolver> solver;
			ActionValueLivenessAnalysis* analysis;
		};

	}	 // namespace detail

#define GEN_PASS_DEF_VALIDATESTORAGEQUALIFIERSPASS
#include "rlc/dialect/Passes.inc"

	struct ValidateStorageQualifiersPass
			: impl::ValidateStorageQualifiersPassBase<ValidateStorageQualifiersPass>
	{
		using impl::ValidateStorageQualifiersPassBase<
				ValidateStorageQualifiersPass>::ValidateStorageQualifiersPassBase;

		void runOnOperation() override
		{
			moveCastsNearUses(getOperation());
			for (auto fun : getOperation().getOps<mlir::rlc::ActionFunction>())
				if (validate(fun).failed())
					signalPassFailure();
		}

		static bool isLocal(mlir::Value value)
		{
			return not mlir::isa<mlir::rlc::FrameType>(value.getType()) and
						 not mlir::isa<mlir::rlc::ContextType>(value.getType());
		}

		// The operations that are, or contain, an action statement.
		static llvm::DenseSet<mlir::Operation*> operationsWithActions(
				mlir::rlc::ActionFunction fun)
		{
			llvm::DenseSet<mlir::Operation*> out;
			fun.walk([&](mlir::Operation* statement) {
				if (not suspends(statement))
					return;
				for (auto* op = statement; op != fun; op = op->getParentOp())
					if (not out.insert(op).second)
						return;
			});
			return out;
		}

		// Returns false if value is surely not used after an action statement that
		// follows its definition, which holds for most of them: those whose uses
		// all come before the next operation of the block that has actions. A path
		// that leaves the block and enters it again defines the value again.
		static bool mayBeUsedAcrossActions(
				mlir::Value value,
				const llvm::DenseSet<mlir::Operation*>& withActions)
		{
			auto* block = value.getParentBlock();
			if (not block->getParent()->hasOneBlock())
				return true;

			auto* current = value.getDefiningOp();
			current = current == nullptr ? &block->front() : current->getNextNode();
			while (current != nullptr and not withActions.contains(current))
				current = current->getNextNode();
			if (current == nullptr)
				return false;

			return llvm::any_of(value.getUsers(), [&](mlir::Operation* user) {
				auto* ancestor = block->findAncestorOpInBlock(*user);
				return ancestor == nullptr or ancestor == current or
							 current->isBeforeInBlock(ancestor);
			});
		}

		static mlir::LogicalResult validate(mlir::rlc::ActionFunction fun)
		{
			bool isValid = true;
			auto withActions = operationsWithActions(fun);
			llvm::DenseSet<mlir::Value> candidates;
			auto addCandidate = [&](mlir::Value value) {
				if (isLocal(value) and mayBeUsedAcrossActions(value, withActions))
					candidates.insert(value);
			};
			for (auto arg : fun.getBody().front().getArguments())
				addCandidate(arg);
			fun.walk([&](mlir::Operation* op) {
				if (mlir::isa<
								mlir::rlc::DeclarationStatement,
								mlir::rlc::ActionStatement>(op))
					for (auto result : op->getResults())
						addCandidate(result);
			});

			if (candidates.empty())
				return mlir::success();

			detail::ActionLiveness liveness(fun, candidates);
			auto isInvalid = [&](mlir::Value value) {
				return candidates.contains(value) and
							 liveness.isUsedAcrossActions(fun, value);
			};

			for (auto arg : fun.getBody().front().getArguments())
			{
				if (not isInvalid(arg))
					continue;
				auto _ = mlir::rlc::logError(
						fun,
						"Action function argument declared as a local variable, but it "
						"is "
						"used in different actions. Rewrite it as frm <name> if this "
						"was intended, this will move it to the action frame.");
				isValid = false;
			}

			fun.walk([&](mlir::rlc::DeclarationStatement statement) {
				if (not isInvalid(statement))
					return;
				auto _ = mlir::rlc::logError(
						statement,
						"Declaration statement declared as a local variable, but it is "
						"used in different actions. Rewrite it as frm <name> if this "
						"was intended, this will move it to the action frame.");
				isValid = false;
			});

			fun.walk([&](mlir::rlc::ActionStatement statement) {
				for (auto result : statement.getResults())
				{
					if (not isInvalid(result))
						continue;
					auto _ = mlir::rlc::logError(
							statement,
							"Action statement declaration is local, but it "
							"is "
							"used in different actions. Rewrite it as frm <name> if this "
							"was intended, this will move it to the action frame.");
					isValid = false;
				}
			});
			return mlir::success(isValid);
		}
	};

	mlir::LogicalResult validateStorageQualifiers(ActionFunction fun)
	{
		moveCastsNearUses(fun);
		return ValidateStorageQualifiersPass::validate(fun);
	}
}	 // namespace mlir::rlc
