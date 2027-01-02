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
#include "llvm/ADT/TypeSwitch.h"
#include "mlir/IR/BuiltinDialect.h"
#include "FunctionReferences.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"

#include "llvm/ADT/StringSet.h"

namespace mlir::rlc
{
#define GEN_PASS_DEF_WARNUNUSEDPASS
#include "rlc/dialect/Passes.inc"

	struct WarnUnusedPass: impl::WarnUnusedPassBase<WarnUnusedPass>
	{
		using impl::WarnUnusedPassBase<WarnUnusedPass>::WarnUnusedPassBase;

		void runOnOperation() override
		{
			// functions used by `const NAME = function()` are called when the
			// process starts
			llvm::StringSet<> initializers;
			for (auto constant :
					 getOperation().getOps<mlir::rlc::ConstantGlobalOp>())
				if (constant.isInitializedByCall())
					initializers.insert(
							mlir::cast<mlir::FlatSymbolRefAttr>(constant.getValues())
									.getValue());

			llvm::StringMap<llvm::SmallVector<NameLiteralAttr, 1>> referenced;
			auto addReferences = [&](mlir::Type type) {
				type.walk([&](mlir::rlc::ValueLiteralType value) {
					if (auto id = mlir::dyn_cast<mlir::rlc::NameLiteralAttr>(value.getValue()))
						referenced[id.getName().getValue()].push_back(id);
				});
			};
			getOperation().walk([&](mlir::rlc::TypeUser user) {
				for (auto use : user.getShugarizedTypes())
					if (use)
						addReferences(use.getType());
			});
			// the function in apply<double>(3)
			getOperation().walk([&](mlir::rlc::TemplateInstantiationOp op) {
				for (auto type :
						 op.getTemplateArguments().getAsValueRange<mlir::TypeAttr>())
					addReferences(type);
			});

			// a trait finds the functions it requires by name when a template
			// checks that a type respects it, which is not a use of them
			llvm::StringSet<> traitRequirements;
			for (auto trait : getOperation().getOps<mlir::rlc::TraitDefinition>())
				for (auto name : trait.getMetaType().getRequestedFunctionNames())
					traitRequirements.insert(name.getValue());

			for (auto& global : getOperation().getBodyRegion().front())
			{
				if (not llvm::isa<mlir::rlc::FunctionOp>(global))
					continue;
				auto fun = llvm::cast<mlir::rlc::FunctionOp>(global);
				auto refs = referenced.find(fun.getUnmangledName());
				if (refs != referenced.end() and
						llvm::any_of(refs->second, [&](NameLiteralAttr id) {
							return matchesFunctionReference(fun, id);
						}))
					continue;
				if (isSynthetic(&global))
					continue;

				if (auto casted = llvm::dyn_cast<mlir::rlc::FunctionOp>(global);
						not casted or
						(casted.getUnmangledName() == "main" and
						 casted.getArgumentTypes().empty()) or
						casted.getUnmangledName() == "init" or
						casted.getUnmangledName() == "drop" or
						casted.getUnmangledName() == "assign" or
						casted.getUnmangledName() == "equal" or
						casted.getUnmangledName() == "score" or
						casted.getUnmangledName() == "not_equal" or
						casted.getUnmangledName() == "get_num_players" or
						casted.getUnmangledName() == "fuzz" or
						casted.getUnmangledName() == "get_current_player" or
						casted.getUnmangledName() == "pretty_print" or
						casted.getUnmangledName() == "append_formatted")
					continue;
				if (initializers.contains(
								llvm::cast<mlir::rlc::FunctionOp>(global).getUnmangledName()))
					continue;
				if (traitRequirements.contains(
								llvm::cast<mlir::rlc::FunctionOp>(global).getUnmangledName()))
					continue;
				if (llvm::cast<mlir::rlc::FunctionOp>(global).getUnmangledName() ==
						entry)
					continue;
				if (auto casted =
								mlir::dyn_cast<mlir::FileLineColLoc>((global.getLoc()));
						casted and casted.getFilename().getValue().contains("stdlib"))
					continue;

				if (llvm::none_of(
								global.getResults(), [](const mlir::OpResult& result) {
									return result.hasNUsesOrMore(1);
								}))
					auto _ = mlir::rlc::logRemark(&global, "Has no users");
			}
		}
	};
}	 // namespace mlir::rlc
