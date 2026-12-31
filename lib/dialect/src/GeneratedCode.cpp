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
#include "GeneratedCode.hpp"

namespace mlir::rlc
{
	ClassType declareGeneratedClass(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			llvm::StringRef name,
			llvm::ArrayRef<ClassFieldAttr> fields)
	{
		auto type =
				ClassType::getNewIdentified(rewriter.getContext(), name, fields, {});
		auto declaration = rewriter.create<ClassDeclaration>(
				loc, type, name, llvm::ArrayRef<mlir::Type>({}), nullptr);
		rewriter.createBlock(&declaration.getBody());
		for (auto field : fields)
			rewriter.create<ClassFieldDeclaration>(
					loc, ClassFieldDeclarationAttr::get(field));
		rewriter.setInsertionPointAfter(declaration);
		markSynthetic(declaration);
		return type;
	}

	AlternativeType declareGeneratedAlternative(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			llvm::StringRef name,
			llvm::ArrayRef<mlir::Type> members)
	{
		auto type = AlternativeType::get(rewriter.getContext(), members, name);
		markSynthetic(
				rewriter.create<TypeAliasOp>(loc, name, type, nullptr, nullptr));
		return type;
	}

	FunctionOp declareGeneratedFunction(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			llvm::StringRef name,
			llvm::ArrayRef<mlir::Type> inputs,
			llvm::ArrayRef<llvm::StringRef> names,
			mlir::TypeRange outputs)
	{
		auto* context = rewriter.getContext();
		auto function = rewriter.create<FunctionOp>(
				loc,
				name,
				mlir::FunctionType::get(context, inputs, outputs),
				FunctionInfoAttr::get(context, names),
				false);
		markSynthetic(function);
		return function;
	}

	mlir::Block* startGeneratedBlock(
			mlir::IRRewriter& rewriter, FunctionOp function, mlir::Region& region)
	{
		auto inputs = function.getFunctionType().getInputs();
		llvm::SmallVector<mlir::Location> locs(inputs.size(), function.getLoc());
		return rewriter.createBlock(&region, {}, inputs, locs);
	}

	void addFrameInputs(
			ActionFunction function,
			llvm::SmallVectorImpl<mlir::Type>& types,
			llvm::SmallVectorImpl<llvm::StringRef>& names)
	{
		types.push_back(function.getClassType());
		names.push_back("frame");
		for (auto [type, name] :
				 llvm::zip(function.getType().getInputs(), function.getArgNames()))
			if (auto casted = mlir::dyn_cast<ContextType>(type))
			{
				types.push_back(casted.getUnderlying());
				names.push_back(name);
			}
	}

	void emitGeneratedIf(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			llvm::function_ref<mlir::Value()> condition,
			llvm::function_ref<void()> then)
	{
		auto statement = rewriter.create<IfStatement>(loc);
		rewriter.createBlock(&statement.getCondition());
		mlir::Value holds = condition();
		rewriter.create<Yield>(loc, mlir::ValueRange({ holds }));
		auto* branch = rewriter.createBlock(&statement.getTrueBranch());
		then();
		if (branch->empty() or
				not mlir::isa<Yield, ReturnStatement>(branch->back()))
		{
			rewriter.setInsertionPointToEnd(branch);
			rewriter.create<Yield>(loc);
		}
		rewriter.createBlock(&statement.getElseBranch());
		rewriter.create<Yield>(loc);
		rewriter.setInsertionPointAfter(statement);
	}

	void emitGeneratedReturn(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			mlir::Type type,
			llvm::function_ref<mlir::Value()> value)
	{
		auto statement = rewriter.create<ReturnStatement>(loc, type);
		rewriter.createBlock(&statement.getBody());
		mlir::Value returned = value();
		rewriter.create<Yield>(loc, mlir::ValueRange({ returned }));
	}

	mlir::Value emitIsInRange(
			mlir::IRRewriter& rewriter,
			mlir::Location loc,
			mlir::Value index,
			int64_t begin,
			int64_t end)
	{
		auto first = rewriter.create<Constant>(loc, begin);
		if (end - begin == 1)
			return rewriter.create<EqualOp>(loc, index, first);
		auto last = rewriter.create<Constant>(loc, end);
		auto lower = rewriter.create<GreaterEqualOp>(loc, index, first);
		auto upper = rewriter.create<LessOp>(loc, index, last);
		return rewriter.create<AndOp>(loc, lower, upper);
	}
}	 // namespace mlir::rlc
