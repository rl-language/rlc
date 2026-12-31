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
#include "Annotations.hpp"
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

	template<typename Declaration>
	void sortFields(Declaration decl)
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
		// a comment can be on the line of an annotation
		return first.getLine() + 1 == second.getLine() or
					 first.getLine() == second.getLine();
	}

	void reinjectMemberFunctions(
			mlir::ModuleOp op, mlir::rlc::ModuleBuilder& builder)
	{
		mlir::IRRewriter rewriter(op);
		mlir::DenseMap<mlir::Type, mlir::rlc::ClassDeclaration> typeToClass;
		mlir::DenseMap<mlir::Type, mlir::rlc::EnumDeclarationOp> typeToEnum;
		mlir::DenseMap<llvm::StringRef, mlir::Type> nameToType;
		// the type of self has the traits of the template parameters, which the
		// type of the class does not have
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
			auto decl = typeToClass.lookup(selfType);
			if (auto cls = mlir::dyn_cast<mlir::rlc::ClassType>(selfType);
					not decl and cls)
				decl = typeToClass.lookup(nameToType.lookup(cls.getName()));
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
		for (auto& decl : typeToEnum)
		{
			sortFields(decl.getSecond());
		}
	}
}	 // namespace

namespace mlir::rlc
{
#define GEN_PASS_DEF_SERIALIZERLPASS
#include "rlc/dialect/Passes.inc"

	// where op begins, which for the first row of a map is the line of the header
	static mlir::Location startOf(mlir::Operation* op)
	{
		if (auto header = op->getAttrOfType<SourceRangeAttr>("map_name_range"))
			return header.getStart();
		return startWithAnnotation(op);
	}

	// the operation printed after op, nullptr if it is the last of its file
	static mlir::Operation* nextWritten(mlir::Operation* op)
	{
		auto file = mlir::cast<mlir::FileLineColLoc>(op->getLoc()).getFilename();
		for (auto* next = op->getNextNode(); next != nullptr;
				 next = next->getNextNode())
		{
			auto loc = mlir::dyn_cast<mlir::FileLineColLoc>(next->getLoc());
			if (not mlir::rlc::isSynthetic(next) and
					not next->hasAttr("map_extra") and
					mlir::isa<mlir::rlc::Serializable>(next) and loc and
					loc.getFilename() == file)
				return next;
		}
		return nullptr;
	}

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

			llvm::StringSet<> packClasses;
			for (auto cls : getOperation().getOps<mlir::rlc::ClassDeclaration>())
				if (auto type = mlir::dyn_cast<ClassType>(cls.getDeclaredType());
						type and llvm::any_of(
												type.getExplicitTemplateParameters(),
												[](mlir::Type parameter) {
													auto casted =
															mlir::dyn_cast<TemplateParameterType>(parameter);
													return casted and casted.getIsPack();
												}))
					packClasses.insert(cls.getName());
			ctx.setPackClasses(&packClasses);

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
						*OS << "map " << name.getValue();
						if (auto trait = op.getAttrOfType<mlir::StringAttr>("map_trait"))
							*OS << " -> " << trait.getValue();
						*OS << ":";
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
					auto* next = nextWritten(&op);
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
								firstWritten(fun.getBody().front()));
						end = result.getShugarizedType().getLocation().getEnd();
					}
					if (next != nullptr and not areConsecutive(end, startOf(next)))
						*OS << "\n";
				}
			}
		}
	};
}	 // namespace mlir::rlc
