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
#include "mlir/Pass/Pass.h"
#include "rlc/dialect/EntryPoint.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/OverloadResolver.hpp"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/SymbolTable.h"

mlir::rlc::FunctionOp mlir::rlc::findEntryFunction(
		mlir::ModuleOp module, const EntryPoint& entry)
{
	for (auto fun : module.getOps<FunctionOp>())
		if (fun.getUnmangledName() == entry.name and
				not fun.getIsMemberFunction() and fun.getTemplateParameters().empty() and
				fun.getFunctionType().getNumInputs() == (entry.takesInput ? 1 : 0))
			return fun;
	return nullptr;
}

namespace mlir::rlc
{
#define GEN_PASS_DEF_EMITENTRYPOINTSPASS
#include "rlc/dialect/Passes.inc"

	static bool isInFile(mlir::Operation* op, llvm::StringRef file)
	{
		auto position = op->getLoc()->findInstanceOf<mlir::FileLineColLoc>();
		if (not position)
			return false;
		std::string name = position.getFilename().getValue().str();
		std::replace(name.begin(), name.end(), '\\', '/');
		return llvm::StringRef(name).ends_with(file);
	}

	static FunctionOp findLibraryFunction(
			mlir::ModuleOp module, llvm::StringRef library)
	{
		auto file = ("entry/" + library + ".rl").str();
		for (auto fun : module.getOps<FunctionOp>())
			if (fun.getUnmangledName() == library and
					not fun.getTemplateParameters().empty() and isInFile(fun, file))
				return fun;
		return nullptr;
	}

	struct EmitEntryPointsPass
			: impl::EmitEntryPointsPassBase<EmitEntryPointsPass>
	{
		using impl::EmitEntryPointsPassBase<
				EmitEntryPointsPass>::EmitEntryPointsPassBase;

		// The action function to use, or null after reporting why there is none.
		ActionFunction findAction()
		{
			ActionFunction withArguments;
			for (auto fun : getOperation().getOps<ActionFunction>())
			{
				if (fun.getUnmangledName() != action)
					continue;
				if (fun.getMainActionType().getNumInputs() == 0)
					return fun;
				withArguments = fun;
			}
			if (withArguments)
				mlir::emitError(withArguments.getLoc())
						<< "action " << action
						<< " takes arguments, so it cannot be started from here. Write an "
							 "action without arguments";
			else
				mlir::emitError(getOperation().getLoc())
						<< "the program has no action " << action
						<< ". Name another one with --action";
			return nullptr;
		}

		// The types of the arguments of a library function that come after the
		// game, or failure.
		mlir::FailureOr<mlir::Type> typeOf(
				ActionFunction action, llvm::StringRef attribute, llvm::StringRef user)
		{
			if (auto type = action->getAttrOfType<mlir::TypeAttr>(attribute))
				return type.getValue();
			return mlir::emitError(action.getLoc())
						 << "action " << action.getUnmangledName() << " needs @classes, for "
						 << user << " to know its actions";
		}

		mlir::LogicalResult emit(const EntryPoint& entry)
		{
			auto module = getOperation();
			auto* context = module.getContext();
			auto library = findLibraryFunction(module, entry.library);
			if (auto written = findEntryFunction(module, entry))
			{
				if (entry.isRequired and library)
					return mlir::emitError(written.getLoc())
								 << "the program has a function " << entry.name
								 << " already, which cannot be used together with "
								 << entry.library;
				return mlir::success();
			}
			// the one who runs the function reports that it does not exist
			if (not library)
				return mlir::success();
			auto start = findAction();
			if (not start)
				return mlir::failure();

			ModuleBuilder builder(module);
			auto& rewriter = builder.getRewriter();
			auto loc = start.getLoc();
			auto parameters = library.getFunctionType().getInputs();

			// The body is written before the function around it, whose type is the
			// one of the call.
			mlir::Region body;
			auto* block = rewriter.createBlock(&body);
			llvm::SmallVector<mlir::Type, 1> inputs;
			llvm::SmallVector<llvm::StringRef, 1> names;
			ClassType choices;
			for (auto parameter : parameters)
				if (auto type = mlir::dyn_cast<ClassType>(parameter);
						type and type.getName() == "Choices")
					choices = type;

			auto declare = [&](llvm::StringRef name, auto makeValue) {
				auto position = rewriter.saveInsertionPoint();
				mlir::Region region;
				rewriter.createBlock(&region);
				mlir::Value value = makeValue();
				rewriter.create<Yield>(loc, mlir::ValueRange({ value }));
				rewriter.restoreInsertionPoint(position);
				auto declaration =
						rewriter.create<DeclarationStatement>(loc, value.getType(), name);
				declaration.getBody().takeBody(region);
				return declaration.getResult();
			};
			auto construct = [&](llvm::StringRef name, mlir::Type type) {
				return declare(name, [&]() -> mlir::Value {
					return rewriter.create<ConstructOp>(loc, type);
				});
			};
			auto call = [&](llvm::StringRef name,
											bool isMember,
											mlir::ValueRange arguments) {
				OverloadResolver resolver(builder.getSymbolTable(), library);
				auto overload = resolver.instantiateOverload(
						rewriter, isMember, loc, name, arguments);
				return overload ? rewriter.create<CallOp>(
															loc, overload, isMember, arguments)
												: CallOp();
			};

			llvm::SmallVector<mlir::Value, 4> arguments;
			arguments.push_back(declare("game", [&]() -> mlir::Value {
				return rewriter
						.create<CallOp>(loc, start.getResult(), false, mlir::ValueRange())
						.getResult(0);
			}));
			const llvm::StringRef types[] = { anyActionTypeAttr, resumptionTypeAttr };
			for (auto [index, attribute] : llvm::enumerate(types))
			{
				if (parameters.size() < index + 2 or parameters[index + 1] == choices)
					break;
				auto type = typeOf(start, attribute, entry.library);
				if (mlir::failed(type))
					return mlir::failure();
				arguments.push_back(construct(index == 0 ? "any" : "groups", *type));
			}
			if (choices)
			{
				auto value = construct("choices", choices);
				arguments.push_back(value);
				CallOp prepared;
				if (entry.takesInput)
				{
					auto type = inputType(module, choices);
					if (not type)
						return mlir::failure();
					inputs.push_back(type);
					names.push_back("input");
					auto input = block->addArgument(type, loc);
					prepared = call("read", true, { value, input });
				}
				else
				{
					auto first = rewriter.create<Constant>(loc, (int64_t) seed);
					auto second = rewriter.create<Constant>(loc, (int64_t) steps);
					prepared = call("randomize", true, { value, first, second });
				}
				if (not prepared)
					return mlir::failure();
				auto printed = rewriter.create<Constant>(
						loc, static_cast<int64_t>(entry.print));
				if (not call("print_steps", true, { value, printed }))
					return mlir::failure();
			}

			mlir::Region returned;
			auto position = rewriter.saveInsertionPoint();
			rewriter.createBlock(&returned);
			auto result = call(entry.library, false, arguments);
			if (not result)
				return mlir::failure();
			// libFuzzer only knows of failures that stop the program
			const bool returns = result.getNumResults() != 0 and
													 not mlir::isa<VoidType>(
															 result.getResult(0).getType()) and
													 not entry.takesInput;
			llvm::SmallVector<mlir::Type, 1> results;
			if (returns)
				results.push_back(result.getResult(0).getType());
			rewriter.create<Yield>(
					loc,
					returns ? mlir::ValueRange({ result.getResult(0) })
									: mlir::ValueRange());
			rewriter.restoreInsertionPoint(position);
			if (returns)
			{
				auto statement = rewriter.create<ReturnStatement>(loc, results[0]);
				statement.getBody().takeBody(returned);
			}
			else
			{
				auto statement = rewriter.create<ExpressionStatement>(loc);
				statement.getBody().takeBody(returned);
				rewriter.create<Yield>(loc);
			}

			rewriter.setInsertionPointToEnd(module.getBody());
			auto type = mlir::FunctionType::get(context, inputs, results);
			auto fun = rewriter.create<FunctionOp>(
					loc, entry.name, type, FunctionInfoAttr::get(context, names), false);
			fun.getBody().takeBody(body);
			markSynthetic(fun);
			return mlir::success();
		}

		// The type of the argument of `read`, which is Vector<Byte>.
		mlir::Type inputType(mlir::ModuleOp module, ClassType choices)
		{
			for (auto fun : module.getOps<FunctionOp>())
				if (fun.getUnmangledName() == "read" and
						fun.getFunctionType().getNumInputs() == 2 and
						fun.getFunctionType().getInput(0) == choices)
					return fun.getFunctionType().getInput(1);
			mlir::emitError(module.getLoc()) << "Choices has no method read";
			return nullptr;
		}

		void runOnOperation() override
		{
			for (const auto& entry : entryPoints)
				if (mlir::failed(emit(entry)))
				{
					signalPassFailure();
					return;
				}
		}
	};
}	 // namespace mlir::rlc
