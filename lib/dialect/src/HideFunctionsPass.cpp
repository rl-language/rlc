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

// Hides the functions that whoever uses the compiled program does not need.
//
// Every function can be called from outside unless its name starts with an
// underscore, so a compiled program holds each one of them, even when all calls
// to it were inlined and even when nobody calls it. Most are instances of the
// templates of the standard library. Given the names of the functions that are
// needed, this makes the others private and erases those nobody reaches.

#include "llvm/ADT/DenseSet.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/GlobPattern.h"
#include "mlir/IR/BuiltinOps.h"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"

namespace mlir::rlc
{
#define GEN_PASS_DEF_HIDEFUNCTIONSPASS
#include "rlc/dialect/Passes.inc"

	// Adds type and what a value of it holds, which has to be created, copied
	// and destroyed from outside too.
	static void addHeldTypes(
			mlir::Type type, llvm::SmallSetVector<mlir::Type, 32>& found)
	{
		llvm::SmallVector<mlir::Type, 16> waiting = { type };
		while (not waiting.empty())
		{
			auto current = waiting.pop_back_val();
			if (current == nullptr or not found.insert(current))
				continue;
			if (auto reference = mlir::dyn_cast<ReferenceType>(current))
				waiting.push_back(reference.getUnderlying());
			else if (auto pointer = mlir::dyn_cast<OwningPtrType>(current))
				waiting.push_back(pointer.getUnderlying());
			else if (auto array = mlir::dyn_cast<ArrayType>(current))
				waiting.push_back(array.getUnderlying());
			else if (auto alternative = mlir::dyn_cast<AlternativeType>(current))
				llvm::append_range(waiting, alternative.getUnderlying());
			else if (auto cls = mlir::dyn_cast<ClassType>(current))
				for (auto member : cls.getMembers())
					waiting.push_back(member.getType());
			else if (auto function = mlir::dyn_cast<mlir::FunctionType>(current))
			{
				llvm::append_range(waiting, function.getInputs());
				llvm::append_range(waiting, function.getResults());
			}
		}
	}

	struct HideFunctionsPass: impl::HideFunctionsPassBase<HideFunctionsPass>
	{
		using impl::HideFunctionsPassBase<HideFunctionsPass>::HideFunctionsPassBase;

		// what the caller asked for: names of functions, and patterns of them
		struct Wanted
		{
			llvm::StringRef text;
			llvm::GlobPattern pattern;
			bool found = false;
		};

		mlir::FailureOr<llvm::SmallVector<Wanted, 8>> parseWanted()
		{
			llvm::SmallVector<Wanted, 8> wanted;
			llvm::SmallVector<llvm::StringRef, 8> parts;
			llvm::StringRef(names).split(parts, ',', -1, /*KeepEmpty=*/false);
			for (auto part : parts)
			{
				part = part.trim();
				auto pattern = llvm::GlobPattern::create(part);
				if (not pattern)
					return mlir::emitError(getOperation().getLoc())
								 << "cannot export " << part << ": "
								 << llvm::toString(pattern.takeError());
				wanted.push_back({ part, std::move(*pattern) });
			}
			return wanted;
		}

		void runOnOperation() override
		{
			auto wanted = parseWanted();
			if (mlir::failed(wanted))
				return signalPassFailure();

			// what the program asked for while it was interpreted
			llvm::StringSet<> marked;
			if (auto exports =
							getOperation()->getAttrOfType<mlir::ArrayAttr>(exportsAttrName))
				for (auto name : exports.getAsRange<mlir::StringAttr>())
					marked.insert(name.getValue());
			if (keep_main)
				marked.insert("main");

			auto isWanted = [&](llvm::StringRef name) {
				bool result = marked.contains(name);
				for (auto& entry : *wanted)
					if (entry.pattern.match(name))
						result = entry.found = true;
				return result;
			};

			llvm::SmallVector<FlatFunctionOp> functions(
					getOperation().getOps<FlatFunctionOp>());
			llvm::DenseSet<mlir::Operation*> visible;
			llvm::SmallSetVector<mlir::Type, 32> types;
			for (auto fun : functions)
			{
				auto name = fun.getUnmangledName();
				// the precondition of a function comes with it
				bool keep = isWanted(name);
				if (name.consume_front("can_"))
					keep = isWanted(name) or keep;
				if (not keep or fun.isInternal())
					continue;
				visible.insert(fun);
				addHeldTypes(fun.getFunctionType(), types);
			}

			bool allFound = true;
			for (auto& entry : *wanted)
				if (not entry.found and not entry.text.contains_insensitive("*") and
						not entry.text.contains_insensitive("?") and
						not entry.text.contains_insensitive("["))
				{
					mlir::emitError(getOperation().getLoc())
							<< "cannot export " << entry.text
							<< ": the program has no function with this name";
					allFound = false;
				}
			if (not allFound)
				return signalPassFailure();

			for (auto fun : functions)
			{
				auto name = fun.getUnmangledName();
				if (not fun.getIsMemberFunction() or
						(name != "init" and name != "drop" and name != "assign") or
						fun.getFunctionType().getNumInputs() == 0)
					continue;
				auto type = fun.getFunctionType().getInput(0);
				if (auto reference = mlir::dyn_cast<ReferenceType>(type))
					type = reference.getUnderlying();
				if (types.contains(type))
					visible.insert(fun);
			}

			for (auto fun : functions)
				if (not visible.contains(fun) and not fun.isDeclaration())
					fun->setAttr(hiddenAttrName, mlir::UnitAttr::get(&getContext()));

			eraseUnreachable(functions, visible);
		}

		void eraseUnreachable(
				llvm::ArrayRef<FlatFunctionOp> functions,
				const llvm::DenseSet<mlir::Operation*>& visible)
		{
			llvm::StringMap<mlir::Operation*> byName;
			for (auto fun : functions)
				byName[fun.getMangledName()] = fun;

			llvm::DenseSet<mlir::Operation*> reached;
			llvm::SmallVector<mlir::Operation*> waiting(
					visible.begin(), visible.end());
			auto addNamed = [&](llvm::StringRef name) {
				if (auto found = byName.find(name); found != byName.end())
					waiting.push_back(found->second);
			};
			auto addReferences = [&](mlir::Operation* op) {
				op->getAttrDictionary().walk([&](mlir::SymbolRefAttr symbol) {
					addNamed(symbol.getRootReference().getValue());
				});
			};
			// the module names the function that initializes its globals
			addReferences(getOperation());
			for (auto& op : getOperation().getBody()->getOperations())
				if (not mlir::isa<FlatFunctionOp>(op))
					op.walk(addReferences);
			while (not waiting.empty())
			{
				auto* fun = waiting.pop_back_val();
				if (reached.insert(fun).second)
					fun->walk(addReferences);
			}
			for (auto fun : functions)
				if (not fun.isDeclaration() and not reached.contains(fun) and
						fun->use_empty())
					fun.erase();
		}
	};
}	 // namespace mlir::rlc
