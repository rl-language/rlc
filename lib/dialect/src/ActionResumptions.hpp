#pragma once

#include "rlc/dialect/Operations.hpp"
#include <algorithm>
#include <functional>
#include <optional>

namespace mlir::rlc
{
	// Where each frame of an action waits, as the frame's resume_index says.
	//
	// The first field of a frame, resume_index, is entryIndex before the
	// action starts and doneIndex once it has ended. In between it is a
	// resumption point of the frame: each action statement gets one, the
	// statements of an actions block share theirs, and points start at
	// firstPoint in every frame.
	//
	// A site made by subaction expansion that forwards every action of a
	// child frame reserves one point for each point of the child, so that
	// the index of the parent tells where the child waits: while the child
	// waits at its point p, the parent stores the point of the site plus
	// p - 1. Every other site has a single point.
	//
	// This is the only description of that numbering: type checking assigns
	// the points, LowerActionPass emits the code that stores and tests them,
	// and the generated functions such as resumption_group read them.
	//
	// Compute the widths before lowering removes the child functions. Only
	// the point of each site lives in the IR.
	class ActionResumptions
	{
		public:
		static constexpr int64_t entryIndex = 0;
		static constexpr int64_t doneIndex = -1;
		static constexpr int64_t firstPoint = 1;

		// the resume indexes at which a site waits: [begin, end)
		struct Range
		{
			int64_t begin;
			int64_t end;

			int64_t width() const { return end - begin; }
			bool contains(int64_t index) const
			{
				return index >= begin and index < end;
			}
		};

		// the action function of a frame type
		using ActionLookup = std::function<ActionFunction(mlir::Type)>;

		explicit ActionResumptions(ModuleBuilder& builder)
				: actionOf([&builder](mlir::Type type) {
						return builder.getActionOf(type).getDefiningOp<ActionFunction>();
					})
		{
		}

		explicit ActionResumptions(ActionLookup actionOf)
				: actionOf(std::move(actionOf))
		{
		}

		// Subaction expansion always yields can child.action(...). The
		// receiver belongs to the precondition region, not the action body.
		static mlir::Value receiver(ActionStatement statement)
		{
			auto& block = statement.getPrecondition().front();
			auto yield = mlir::cast<Yield>(block.getTerminator());
			auto call = yield.getArguments().front().getDefiningOp<CallOp>();
			assert(call && call.getCallee().getDefiningOp<CanOp>());
			return call.getArgOperands().front();
		}

		// the number of points of a frame, including the entire final site,
		// which can itself forward a multi-point child
		int64_t numResumptionPoints(ActionFunction function)
		{
			auto type = function.getClassType();
			auto found = frameWidths.find(type);
			if (found != frameWidths.end())
				return found->second;

			int64_t count = 0;
			function.walk([&](ActionStatement statement) {
				int64_t point = statement.getResumptionPoint();
				count = std::max(count, point - firstPoint + siteWidth(statement));
			});
			assert(count > 0);
			return frameWidths[type] = count;
		}

		// the number of points the site of statement reserves
		int64_t siteWidth(ActionStatement statement)
		{
			if (!isSynthetic(statement))
				return 1;
			auto cached = siteWidths.find(statement);
			if (cached != siteWidths.end())
				return cached->second;

			auto type = receiver(statement).getType();
			auto function = actionOf(type);
			auto group = statement->getParentOfType<ActionsStatement>();
			// Each frame contributes all its actions. A larger block waits
			// on multiple frames, so it has no single child to propagate.
			if (group.getActions().size() != function.getActions().size())
				return siteWidths[statement] = 1;
			return siteWidths[statement] = numResumptionPoints(function);
		}

		// whether the site of statement forwards the points of a child frame
		bool forwardsChild(ActionStatement statement)
		{
			return siteWidth(statement) > 1;
		}

		// the resume indexes of the frame in which statement can run
		Range range(ActionStatement statement)
		{
			int64_t begin = statement.getResumptionPoint();
			return Range{ begin, begin + siteWidth(statement) };
		}

		// what to add to the resume index of the child of the forwarding site
		// at sitePoint to get the index of the parent
		static int64_t childOffset(int64_t sitePoint)
		{
			return sitePoint - firstPoint;
		}

		static int64_t childOffset(ActionStatement statement)
		{
			return childOffset(statement.getResumptionPoint());
		}

		// the resume index of the child of the forwarding site at sitePoint,
		// when the parent waits at parentIndex inside the range of the site
		static int64_t childIndex(int64_t sitePoint, int64_t parentIndex)
		{
			return parentIndex - childOffset(sitePoint);
		}

		// A child waits somewhere only while its index is a point: a child
		// that has not started or has ended does not move the parent off the
		// first point of the site, which keeps sentinel values from enabling
		// an unrelated continuation.
		static bool childIsWaiting(int64_t childIndex)
		{
			return childIndex >= firstPoint;
		}

		// The resume index the frame stores when it suspends at the site of
		// statement. childIndex is the resume index of the child frame for
		// sites that forward one, and is ignored for the others.
		int64_t indexToStore(
				ActionStatement statement, std::optional<int64_t> childIndex)
		{
			int64_t base = statement.getResumptionPoint();
			if (not forwardsChild(statement))
				return base;
			assert(childIndex.has_value());
			if (not childIsWaiting(*childIndex))
				return base;
			return *childIndex + childOffset(statement);
		}

		// the action statements of function that can run when its frame has
		// resume index index, in the order they are written
		llvm::SmallVector<ActionStatement, 2> waitingAt(
				ActionFunction function, int64_t index)
		{
			llvm::SmallVector<ActionStatement, 2> found;
			function.walk([&](ActionStatement statement) {
				if (range(statement).contains(index))
					found.push_back(statement);
			});
			return found;
		}

		private:
		ActionLookup actionOf;
		llvm::DenseMap<mlir::Type, int64_t> frameWidths;
		llvm::DenseMap<ActionStatement, int64_t> siteWidths;
	};
}
