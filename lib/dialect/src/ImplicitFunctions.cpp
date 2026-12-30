#include "ImplicitFunctions.hpp"

namespace mlir::rlc
{
	ImplicitFunctions::ImplicitFunctions(
			ModuleBuilder& builder, mlir::ModuleOp module, Kinds kinds)
			: builder(builder), module(module), kinds(kinds), copies(builder)
	{
		// functions that were only declared until now
		for (auto function : module.getOps<FunctionOp>())
		{
			if (not function.getBody().empty())
				continue;
			auto name = function.getUnmangledName();
			auto arguments = function.getFunctionType().getNumInputs();
			if (kinds.assign and name == builtinOperatorName<AssignOp>() and
					arguments == 2)
				withoutBody.emplace_back(function, &ImplicitFunctions::writeAssign);
			if (kinds.init and name == builtinOperatorName<InitOp>() and
					arguments == 1)
				withoutBody.emplace_back(function, &ImplicitFunctions::writeInit);
			if (kinds.drop and name == "drop" and arguments == 1)
				withoutBody.emplace_back(function, &ImplicitFunctions::writeDrop);
		}
	}

	void ImplicitFunctions::addWholeModule()
	{
		for (auto& op : module.getBodyRegion().front())
			add(&op);
	}

	mlir::LogicalResult ImplicitFunctions::run()
	{
		while (true)
		{
			if (not added.empty())
			{
				auto* op = added.front();
				added.pop_front();
				if (visit(op).failed())
					return mlir::failure();
			}
			else if (not withoutBody.empty())
			{
				auto [function, write] = withoutBody.front();
				withoutBody.pop_front();
				(this->*write)(function);
				add(function);
			}
			else
				return mlir::success();
		}
	}

	mlir::LogicalResult ImplicitFunctions::visit(mlir::Operation* root)
	{
		// compile time functions are evaluated, not lowered
		const bool lowered = not mlir::isa<CompileTimeFunctionOp>(root);
		llvm::SmallVector<ImplicitAssignOp> assigns;
		llvm::SmallVector<ConstructOp> constructs;
		llvm::SmallVector<InplaceInitializeOp> initializations;

		const auto requestAll = [&](mlir::Type type) {
			requestAssign(type);
			requestInit(type);
			requestDrop(type);
		};

		root->walk([&](mlir::Operation* op) {
			// compile time functions use the types of aliases when evaluated
			if (auto alias = mlir::dyn_cast<TypeAliasOp>(op))
				requestAll(alias.getAliased());
			else if (auto declaration = mlir::dyn_cast<ClassDeclaration>(op))
				requestAll(declaration.getType());
			else if (auto action = mlir::dyn_cast<ActionFunction>(op))
			{
				requestAssign(action.getClassType());
				requestInit(action.getClassType());
			}
			else if (auto destroy = mlir::dyn_cast<DestroyOp>(op))
				requestDrop(destroy.getOperand().getType());
			else if (auto assign = mlir::dyn_cast<ImplicitAssignOp>(op))
			{
				if (lowered)
					assigns.push_back(assign);
			}
			else if (auto construct = mlir::dyn_cast<ConstructOp>(op))
			{
				if (lowered)
					constructs.push_back(construct);
			}
			else if (auto init = mlir::dyn_cast<InplaceInitializeOp>(op))
				initializations.push_back(init);
		});

		if (kinds.assign)
			for (auto op : assigns)
				if (lower(op).failed())
					return mlir::failure();
		if (kinds.init)
		{
			for (auto op : constructs)
				lower(op);
			for (auto op : initializations)
				lower(op);
		}

		if (onVisited)
			onVisited(root);
		return mlir::success();
	}
}	 // namespace mlir::rlc
