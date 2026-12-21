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
#include "llvm/ADT/TypeSwitch.h"
#include "mlir/IR/BuiltinDialect.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"

namespace
{
	bool comesBefore(mlir::Location l, mlir::Location r)
	{
		auto first = mlir::dyn_cast<mlir::FileLineColLoc>(l);
		auto second = mlir::dyn_cast<mlir::FileLineColLoc>(r);
		if (not first or not second)
			return true;
		return first.getLine() < second.getLine();
	}

	void sortFields(mlir::rlc::ClassDeclaration decl)
	{
		if (decl.getBody().front().getOperations().empty())
			return;

		llvm::SmallVector<mlir::Operation*, 2> ops;
		for (auto& op : decl.getBody().getOps())
			ops.push_back(&op);

		llvm::sort(ops, [](mlir::Operation* l, mlir::Operation* r) {
			return comesBefore(l->getLoc(), r->getLoc());
		});
		for (size_t i = 1; i != ops.size(); i++)
			ops[i]->moveAfter(ops[i - 1]);
	}

	bool areConsecutive(mlir::Location l, mlir::Location r)
	{
		auto first = mlir::dyn_cast<mlir::FileLineColLoc>(l);
		auto second = mlir::dyn_cast<mlir::FileLineColLoc>(r);
		if (not first or not second)
			return false;
		return first.getLine() + 1 == second.getLine();
	}

	void reinjectMemberFunctions(
			mlir::ModuleOp op, mlir::rlc::ModuleBuilder& builder)
	{
		mlir::IRRewriter rewriter(op);
		mlir::DenseMap<mlir::Type, mlir::rlc::ClassDeclaration> typeToClass;
		mlir::DenseMap<mlir::Type, mlir::rlc::EnumDeclarationOp> typeToEnum;
		mlir::DenseMap<llvm::StringRef, mlir::Type> nameToType;
		llvm::SmallVector<mlir::rlc::FunctionOp, 2> funs;
		for (auto fun : op.getOps<mlir::rlc::FunctionOp>())
			if (fun.getIsMemberFunction())
				funs.push_back(fun);

		for (auto cls : op.getOps<mlir::rlc::ClassDeclaration>())
		{
			typeToClass[cls.getDeclaredType()] = cls;
			rewriter.createBlock(&cls.getBody());
			nameToType[cls.getName()] = cls.getDeclaredType();
		}

		for (auto enumT : op.getOps<mlir::rlc::EnumDeclarationOp>())
		{
			typeToEnum[nameToType[enumT.getName()]] = enumT;
		}

		for (auto fun : funs)
		{
			auto selfType = fun.getArgumentTypes()[0];
			auto decl = typeToClass[selfType];
			if (typeToEnum.contains(selfType))
			{
				auto casted = typeToEnum[selfType];
				fun->moveBefore(
						&casted.getBody().front(), casted.getBody().front().end());
			}
			else
			{
				auto casted = mlir::cast<mlir::rlc::ClassDeclaration>(decl);
				fun->moveBefore(
						&casted.getBody().front(), casted.getBody().front().end());
			}
		}

		for (auto& decl : typeToClass)
		{
			sortFields(decl.getSecond());
		}
	}
}	 // namespace

namespace mlir::rlc
{
#define GEN_PASS_DEF_SERIALIZERLPASS
#include "rlc/dialect/Passes.inc"

	struct SerializeRLPass: impl::SerializeRLPassBase<SerializeRLPass>
	{
		using impl::SerializeRLPassBase<SerializeRLPass>::SerializeRLPassBase;

		void runOnOperation() override
		{
			mlir::rlc::ModuleBuilder builder(getOperation());
			mlir::rlc::SerializationContext ctx(builder);
			llvm::formatted_raw_ostream formatted(*OS);
			ctx.setColumnStream(&formatted);
			auto* OS = &formatted;
			reinjectMemberFunctions(getOperation(), builder);

			for (auto& op : getOperation().getOps())
			{
				if (mlir::rlc::isSynthetic(&op))
					continue;
				auto loc = mlir::cast<mlir::FileLineColLoc>(op.getLoc());
				if (not file_to_serialize.empty() and
						loc.getFilename() != file_to_serialize)
					continue;
				if (auto casted = mlir::dyn_cast<mlir::rlc::Serializable>(op))
				{
					if (op.hasAttr("map_extra"))
						continue;
					if (auto name = op.getAttrOfType<mlir::StringAttr>("map_header"))
					{
						*OS << "map " << name.getValue() << ":";
						if (auto comment =
										op.getAttrOfType<mlir::StringAttr>("map_comment"))
							*OS << " #" << comment.getValue();
						else
							*OS << "\n";
					}
					if (op.hasAttr("map_row"))
					{
						auto indent = ctx.increaseIndent();
						casted.serialize(*OS, ctx);
					}
					else
						casted.serialize(*OS, ctx);
					auto* next = op.getNextNode();
					while (next && next->hasAttr("map_extra"))
						next = next->getNextNode();
					// Wrapping a type must not introduce a blank line on the next
					// format pass. Measure the gap from the end of the written type.
					mlir::Location end = casted.getLoc();
					if (auto alias = mlir::dyn_cast<TypeAliasOp>(op))
					{
						if (auto type = alias.getShugarizedType())
							end = type->getLocation().getEnd();
					}
					if (auto fun = mlir::dyn_cast<CompileTimeFunctionOp>(op);
							fun and op.hasAttr("map_row"))
					{
						auto result = mlir::cast<ReturnTypeStatement>(
								fun.getBody().front().front());
						end = result.getShugarizedType().getLocation().getEnd();
					}
					if (next == nullptr or not areConsecutive(end, next->getLoc()))
						*OS << "\n";
				}
			}
		}
	};
}	 // namespace mlir::rlc
