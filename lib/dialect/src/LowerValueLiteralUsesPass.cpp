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
#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/PatternMatch.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"

namespace mlir::rlc
{
#define GEN_PASS_DEF_LOWERVALUELITERALUSESPASS
#include "rlc/dialect/Passes.inc"

	// assigns to target, whose fields are not initialized, the value of a value
	// template argument
	static void assignValue(
			mlir::IRRewriter& rewriter,
			mlir::Location location,
			mlir::Value target,
			mlir::Type type,
			mlir::Attribute value)
	{
		if (auto alias = mlir::dyn_cast<AliasType>(type))
			return assignValue(
					rewriter, location, target, alias.getUnderlying(), value);

		auto assignBuiltin = [&](mlir::Value constant) {
			rewriter.create<BuiltinAssignOp>(location, target, constant);
		};
		if (auto member = mlir::dyn_cast<EnumValueAttr>(value))
		{
			auto field = rewriter.create<MemberAccess>(location, target, 0);
			rewriter.create<BuiltinAssignOp>(
					location,
					field,
					rewriter.create<Constant>(location, int64_t(member.getIndex())));
			return;
		}
		if (auto boolean = mlir::dyn_cast<mlir::BoolAttr>(value))
			return assignBuiltin(
					rewriter.create<Constant>(location, bool(boolean.getValue())));
		if (auto integer = mlir::dyn_cast<mlir::IntegerAttr>(value))
		{
			if (mlir::cast<IntegerType>(type).getSize() == 8)
				return assignBuiltin(rewriter.create<Constant>(
						location, int8_t(integer.getValue().getSExtValue())));
			return assignBuiltin(rewriter.create<Constant>(
					location, int64_t(integer.getValue().getSExtValue())));
		}
		if (auto real = mlir::dyn_cast<mlir::FloatAttr>(value))
			return assignBuiltin(
					rewriter.create<Constant>(location, real.getValueAsDouble()));
		if (auto string = mlir::dyn_cast<mlir::StringAttr>(value))
		{
			auto literal =
					rewriter.create<StringLiteralOp>(location, string.getValue());
			rewriter.create<AssignOp>(location, target, literal);
			return;
		}

		auto elements = mlir::cast<mlir::ArrayAttr>(value);
		if (auto array = mlir::dyn_cast<ArrayType>(type))
		{
			for (auto [index, element] : llvm::enumerate(elements))
			{
				auto access = rewriter.create<ArrayAccess>(
						location,
						target,
						rewriter.create<Constant>(location, int64_t(index)));
				assignValue(
						rewriter, location, access, array.getUnderlying(), element);
			}
			return;
		}
		// the active type of an alternative is built on its own and assigned, so
		// that the alternative records which type it holds
		if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
		{
			auto index = mlir::cast<mlir::IntegerAttr>(elements[0]).getInt();
			auto memberType = alternative.getUnderlying()[index];
			auto member =
					rewriter.create<UninitializedConstruct>(location, memberType);
			assignValue(rewriter, location, member, memberType, elements[1]);
			rewriter.create<AssignOp>(location, target, member);
			return;
		}
		auto cls = mlir::cast<ClassType>(type);
		for (auto [index, member, element] :
				 llvm::enumerate(cls.getMembers(), elements))
		{
			auto access = rewriter.create<MemberAccess>(location, target, index);
			assignValue(rewriter, location, access, member.getType(), element);
		}
	}

	struct LowerValueLiteralUsesPass
			: impl::LowerValueLiteralUsesPassBase<LowerValueLiteralUsesPass>
	{
		using impl::LowerValueLiteralUsesPassBase<
				LowerValueLiteralUsesPass>::LowerValueLiteralUsesPassBase;

		void runOnOperation() override
		{
			llvm::SmallVector<ValueLiteralUse, 4> uses;
			getOperation().walk([&](ValueLiteralUse use) {
				if (mlir::isa<ValueLiteralType>(use.getInputType()))
					uses.push_back(use);
			});

			mlir::IRRewriter rewriter(&getContext());
			for (auto use : uses)
			{
				auto literal = mlir::cast<ValueLiteralType>(use.getInputType());
				rewriter.setInsertionPoint(use);
				auto variable = rewriter.create<UninitializedConstruct>(
						use.getLoc(), use.getResult().getType());
				assignValue(
						rewriter,
						use.getLoc(),
						variable,
						literal.getValueType(),
						literal.getValue());
				rewriter.replaceOp(use, variable.getResult());
			}
		}
	};
}	 // namespace mlir::rlc
