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
#include <deque>

#include "ImplicitFunctions.hpp"
#include "LowerForFields.hpp"
#include "TemplateArguments.hpp"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/ADT/TypeSwitch.h"
#include "mlir/IR/BuiltinDialect.h"
#include "mlir/IR/IRMapping.h"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Lifecycle.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/TypeRequirements.hpp"
#include "rlc/dialect/TypeSubstitution.hpp"
#include "rlc/dialect/TemplateActions.hpp"
#include "rlc/dialect/conversion/TypeConverter.h"

namespace mlir::rlc
{

#define GEN_PASS_DEF_INSTANTIATETEMPLATESPASS
#include "rlc/dialect/Passes.inc"

	static bool isFullyDeterminedInstantiation(
			mlir::rlc::TemplateInstantiationOp op)
	{
		for (auto type : op.getType().getInputs())
			if (isTemplateType(type).succeeded())
				return false;
		for (auto type : op.getTemplateArguments().getAsValueRange<mlir::TypeAttr>())
			if (isTemplateType(type).succeeded())
				return false;
		return true;
	}

	static mlir::rlc::ClassDeclaration instantiateStructDeclaration(
			mlir::ModuleOp op,
			mlir::rlc::ClassType type,
			mlir::rlc::ClassDeclaration originalDecl)
	{
		assert(isTemplateType(originalDecl.getType()).succeeded());
		mlir::IRRewriter rewriter(op.getContext());
		rewriter.setInsertionPoint(originalDecl);
		auto decl = rewriter.create<mlir::rlc::ClassDeclaration>(
				originalDecl.getLoc(),
				type,
				originalDecl.getNameAttr(),
				rewriter.getArrayAttr({}),
				nullptr);
		mlir::IRMapping mapping;
		originalDecl.getBody().cloneInto(&decl.getBody(), mapping);
		return decl;
	}

	struct InstantiateTemplatesPass
			: impl::InstantiateTemplatesPassBase<InstantiateTemplatesPass>
	{
		using impl::InstantiateTemplatesPassBase<
				InstantiateTemplatesPass>::InstantiateTemplatesPassBase;

		// if the template instantiation refers to a trait, resolves the real
		// function the trait was poiting at, and returns a template instantiation
		// to it.
		mlir::Value replaceTraitInstantiationWithUnderlyingFunctionInstantiation(
				mlir::IRRewriter& rewriter,
				mlir::rlc::ValueTable& symbolTable,
				mlir::rlc::TemplateInstantiationOp op)

		{
			auto trait =
					op.getInputTemplate().getDefiningOp<mlir::rlc::TraitDefinition>();
			if (not trait)
				return op;

			auto resolver = mlir::rlc::OverloadResolver::forTrait(symbolTable);
			rewriter.setInsertionPoint(op);
			size_t index = 0;
			for (auto result : trait.getResults())
				if (result != op.getInputTemplate())
					index++;
				else
					break;

			auto name = mlir::cast<mlir::StringAttr>(
											trait.getMetaType().getRequestedFunctionNames()[index])
											.getValue();
			auto inputs = op.getType().getInputs();
			auto newInstantiation = resolver.instantiateOverload(
					rewriter,
					resolver.isTraitFunctionMember(op.getLoc(), name, inputs),
					op.getLoc(),
					name,
					inputs);

			if (newInstantiation == nullptr)
			{
				op->emitError(
						llvm::Twine("could not find overload for function ") +
						trait.getMetaType().getRequestedFunctionNames()[index].strref());
				op.getType().dump();
				op->getParentOfType<mlir::rlc::FunctionOp>().dump();
				abort();
			}

			op.replaceAllUsesWith(newInstantiation);
			op.erase();
			return newInstantiation;
		}

		// the functions called through template parameters are known now
		mlir::LogicalResult resolveFunctionParameters(
				mlir::IRRewriter& rewriter, mlir::Operation* clone)
		{
			llvm::SmallVector<ValueLiteralUse, 2> uses;
			clone->walk([&](ValueLiteralUse use) {
				if (mlir::isa<mlir::FunctionType>(use.getResult().getType()) and
						mlir::isa<ValueLiteralType>(use.getInputType()))
					uses.push_back(use);
			});
			for (auto use : uses)
			{
				auto type = mlir::cast<mlir::FunctionType>(use.getResult().getType());
				auto function =
						use.getReferencedFunction(use.getInputType(), type.getInputs());
				if (not function)
					return mlir::failure();
				for (auto* user : llvm::make_early_inc_range(use->getUsers()))
				{
					auto call = mlir::dyn_cast<CallOp>(user);
					if (call)
						call.setIsMemberCall(function.getIsMemberFunction());
					if (not call or call.getNumResults() == 0 or
							not mlir::isa<VoidType>(call.getResult(0).getType()))
						continue;
					// a template cannot know that the function returns nothing
					for (auto* destroy :
							 llvm::make_early_inc_range(call.getResult(0).getUsers()))
						if (mlir::isa<DestroyOp>(destroy))
							destroy->erase();
					if (not call.getResult(0).use_empty())
						return logError(
								call,
								"Call of void returning function cannot be used as "
								"expression");
					rewriter.setInsertionPoint(call);
					rewriter.create<CallOp>(
							call.getLoc(), function.getResult(), function.getIsMemberFunction(), call.getArgs());
					rewriter.eraseOp(call);
				}
				rewriter.replaceOp(use, function.getResult());
			}
			return mlir::success();
		}

		bool compileTimeEvaluationFailed = false;

		// The names of functions tell them apart by the types they receive, and
		// those of make<Int>() and make<Bool>() are the same. They are called
		// make_Int and make_Bool, in the wrappers too.
		void renameInstance(
				OverloadResolver& resolver,
				mlir::rlc::TemplateInstantiationOp op,
				mlir::rlc::FunctionOp original,
				mlir::rlc::FunctionOp instance)
		{
			auto inputsOnly = [](mlir::FunctionType type) {
				return mlir::FunctionType::get(type.getContext(), type.getInputs(), {});
			};
			// the wrappers tell apart functions with the same name by their
			// arguments
			auto signature = [&](llvm::StringRef name, mlir::rlc::FunctionOp function) {
				return mlir::rlc::mangledName(
						name,
						function.getIsMemberFunction(),
						inputsOnly(function.getFunctionType()));
			};
			if (functionNames.empty())
				for (auto function : getOperation().getOps<mlir::rlc::FunctionOp>())
					functionNames.insert(
							signature(function.getUnmangledName(), function));

			auto deduced = resolver.deduceInstantiation(
					op.getLoc(),
					inputsOnly(original.getFunctionType()),
					inputsOnly(op.getType()));
			std::string name = original.getUnmangledName().str();
			for (auto [parameter, argument] : llvm::zip_equal(
							 original.getTemplateParameters().getAsValueRange<mlir::TypeAttr>(),
							 op.getTemplateArguments().getAsValueRange<mlir::TypeAttr>()))
			{
				if (deduced.lookup(parameter))
					continue;
				name += "_";
				// Vector<Int> gives Vector_Int
				for (char c : prettyType(argument))
					if (llvm::isAlnum(c))
						name += c;
					else if (name.back() != '_')
						name += '_';
				while (name.back() == '_')
					name.pop_back();
			}
			auto unique = name;
			for (size_t i = 2; not functionNames.insert(signature(unique, instance)).second; i++)
				unique = name + "_" + std::to_string(i);
			instance.setUnmangledName(unique);
		}
		llvm::StringSet<> functionNames;

		mlir::Value instantiate(
				mlir::rlc::ModuleBuilder& builder,
				mlir::IRRewriter& rewriter,
				mlir::rlc::ValueTable& symbolTable,
				mlir::rlc::TemplateInstantiationOp op)
		{
			rewriter.setInsertionPoint(op.getInputTemplate().getDefiningOp());
			OverloadResolver resolver(builder.getSymbolTable());
			auto original =
					mlir::cast<mlir::rlc::FunctionOp>(op.getInputTemplate().getDefiningOp());
			auto* clone = rewriter.clone(*original);

			resolver
					.deduceInstantiation(
							op.getLoc(),
							op.getInputTemplate().getType(),
							op.getType(),
							original.getTemplateParameters(),
							op.getTemplateArguments())
					.applyTo(clone);
			if (not op.getTemplateArguments().empty())
				renameInstance(
						resolver, op, original, mlir::cast<mlir::rlc::FunctionOp>(clone));

			clone->walk([](MemberAccess access) {
				if (!access->hasAttr("after_pack"))
					return;
				access.setMemberIndex(concreteMemberIndex(
						access, access.getValue().getType(), access.getMemberIndex()));
				access->removeAttr("after_pack");
			});

			// calls to compile time functions that depended on the template
			// parameters can be evaluated now
			if (mlir::rlc::evaluateCompileTimeConstructs(clone).failed())
				compileTimeEvaluationFailed = true;

			if (resolveFunctionParameters(rewriter, clone).failed())
				compileTimeEvaluationFailed = true;

			if (failed(lowerCheckedFields(builder, clone)))
				compileTimeEvaluationFailed = true;
			lowerIsOperations(clone, symbolTable);
			if (checkAndEraseRequirements(
							getOperation(),
							clone,
							symbolTable,
							/*skipBranches=*/false,
							[&] {
								auto name =
										mlir::cast<mlir::rlc::FunctionOp>(clone).getUnmangledName();
								mlir::emitRemark(op.getLoc())
										<< "in the instantiation of " << name << " used here";
							})
							.failed())
				compileTimeEvaluationFailed = true;
			lowerAssignOps(builder, clone);
			lowerConstructOps(builder, clone);

			return clone->getResult(0);
		}

		struct AlreadyReplacedMapEntry
		{
			public:
			mlir::Operation* originalTemplate;
			mlir::Type instationationType;
			mlir::Attribute templateArguments;

			bool operator<(const AlreadyReplacedMapEntry& other) const
			{
				return std::tuple{ originalTemplate,
													 instationationType.getAsOpaquePointer(),
													 templateArguments.getAsOpaquePointer() } <
							 std::tuple{ other.originalTemplate,
													 other.instationationType.getAsOpaquePointer(),
													 other.templateArguments.getAsOpaquePointer() };
			}
		};

		void runOnOperation() override
		{
			std::map<AlreadyReplacedMapEntry, mlir::Value> alreadyReplaced;
			mlir::IRRewriter rewriter(&getContext());

			llvm::DenseSet<mlir::Type> alreadDeclared;
			llvm::StringMap<mlir::rlc::ClassDeclaration> originalEntiDecl;
			for (auto decl : getOperation().getOps<mlir::rlc::ClassDeclaration>())
			{
				alreadDeclared.insert(decl.getType());
				originalEntiDecl[decl.getName()] = decl;
			}
			mlir::rlc::ModuleBuilder builder(getOperation());
			// instances have the names of their templates
			mlir::rlc::FunctionNamesScope names(getOperation());
			// The implicit functions are added to the table when declared. Instances
			// are not: calls find their template, which gives the same instance.
			mlir::rlc::ModuleBuilderScope shared(getOperation(), builder);

			// Templates are cloned and never modified, so only what this pass adds
			// to the module can need something new. It goes in these two queues,
			// and nothing is searched again.
			std::deque<mlir::rlc::TemplateInstantiationOp> toInstantiate;
			ImplicitFunctions implicit(
					builder, getOperation(), { .assign = true, .init = true, .drop = true });

			// the classes in the signatures of functions are visible outside
			const auto declareClasses = [&](mlir::FunctionType type) {
				for (auto types : { type.getInputs(), type.getResults() })
					for (auto type : types)
					{
						auto cls = mlir::dyn_cast<mlir::rlc::ClassType>(type);
						if (not cls or alreadDeclared.contains(cls))
							continue;
						// Path types are made by the compiler, with no declaration to
						// instantiate: their body is complete already.
						auto original = originalEntiDecl.lookup(cls.getName());
						if (not original)
							continue;
						alreadDeclared.insert(cls);
						implicit.add(
								instantiateStructDeclaration(getOperation(), cls, original));
					}
			};

			implicit.onVisited = [&](mlir::Operation* added) {
				// compile time functions are only evaluated, never instantiated
				if (mlir::isa<mlir::rlc::CompileTimeFunctionOp>(added))
					return;
				if (auto fun = mlir::dyn_cast<mlir::rlc::FunctionOp>(added))
					declareClasses(fun.getType());
				if (auto action = mlir::dyn_cast<mlir::rlc::ActionFunction>(added))
					for (auto type : action.getResultTypes())
						if (auto fun = mlir::dyn_cast<mlir::FunctionType>(type))
							declareClasses(fun);
				if (lowerDestructors(implicit.getDestructors(), builder, added)
								.failed())
					compileTimeEvaluationFailed = true;
				added->walk<mlir::WalkOrder::PreOrder>(
						[&](mlir::rlc::TemplateInstantiationOp op) {
							if (isFullyDeterminedInstantiation(op))
								toInstantiate.push_back(op);
						});
			};

			implicit.addWholeModule();
			while (true)
			{
				// Instantiating evaluates calls, so every function must have its
				// body before.
				if (implicit.run().failed())
					return signalPassFailure();
				if (toInstantiate.empty())
					break;
				auto op = toInstantiate.front();
				toInstantiate.pop_front();

				// a template that calls another one contains an instantiation, which
				// can itself be instantiated: go to the function directly
				while (auto inner = op.getInputTemplate()
																.getDefiningOp<mlir::rlc::TemplateInstantiationOp>())
					op.getInputTemplateMutable().assign(inner.getInputTemplate());

				mlir::Value function =
						replaceTraitInstantiationWithUnderlyingFunctionInstantiation(
								rewriter, builder.getSymbolTable(), op);
				op = function.getDefiningOp<mlir::rlc::TemplateInstantiationOp>();
				if (not op)
					continue;

				auto input = op.getInputTemplate();
				if (input.getDefiningOp()->hasAttr(actionTemplatePartAttr))
				{
					auto copy = resolveActionTemplatePart(
							mlir::cast<FunctionOp>(input.getDefiningOp()), op.getType());
					if (not copy)
					{
						emitMissingActionTemplateCopy(op.getLoc(), op.getType());
						return signalPassFailure();
					}
					op.replaceAllUsesWith(copy);
					op.erase();
					continue;
				}
				if (isTemplateType(input.getType()).failed() and
						op.getTemplateArguments().empty())
				{
					op.replaceAllUsesWith(input);
					op.erase();
					continue;
				}

				auto [instance, isNew] = alreadyReplaced.try_emplace(
						AlreadyReplacedMapEntry{ input.getDefiningOp(),
																		 op.getType(),
																		 op.getTemplateArguments() });
				if (isNew)
				{
					instance->second =
							instantiate(builder, rewriter, builder.getSymbolTable(), op);
					implicit.add(instance->second.getDefiningOp());
				}
				op.replaceAllUsesWith(instance->second);
				op.erase();
			}

			if (compileTimeEvaluationFailed)
				return signalPassFailure();

			// types as Round<T>, in what was just instantiated
			for (auto& [key, instance] : alreadyReplaced)
				if (checkActionTemplateCopies(instance.getDefiningOp()).failed())
				{
					mlir::emitRemark(instance.getDefiningOp()->getLoc())
							<< "in the instantiation of "
							<< mlir::cast<FunctionOp>(instance.getDefiningOp())
										 .getUnmangledName();
					return signalPassFailure();
				}

			llvm::SmallVector<mlir::rlc::FunctionOp> templates;
			for (auto op : getOperation().getOps<mlir::rlc::FunctionOp>())
			{
				if (op.isTemplate().succeeded())
					templates.push_back(op);
			}

			for (auto op : templates)
			{
				op.getOperation()->dropAllUses();
				op.erase();
			}

			// x is Trait makes the functions of the trait available, and those that
			// are templates themselves stay when they are not called
			llvm::SmallVector<TemplateInstantiationOp> unused;
			getOperation().walk<mlir::WalkOrder::PreOrder>([&](mlir::Operation* op) {
				if (mlir::isa<mlir::rlc::CompileTimeFunctionOp>(op))
					return mlir::WalkResult::skip();
				if (auto casted = mlir::dyn_cast<TemplateInstantiationOp>(op);
						casted and casted->use_empty())
					unused.push_back(casted);
				return mlir::WalkResult::advance();
			});
			for (auto op : unused)
				op.erase();

			llvm::DenseSet<mlir::rlc::ClassDeclaration> templateDecl;
			for (auto decl : getOperation().getOps<mlir::rlc::ClassDeclaration>())
			{
				if (isTemplateType(decl.getType()).succeeded())
					templateDecl.insert(decl);
			}
			for (auto& originalDecl : templateDecl)
				originalDecl.erase();

			getOperation().walk<mlir::WalkOrder::PreOrder>([&](mlir::Operation* op) {
				if (mlir::isa<mlir::rlc::CompileTimeFunctionOp>(op))
					return mlir::WalkResult::skip();
				if (mlir::isa<mlir::rlc::TemplateInstantiationOp>(op))
				{
					op->getParentOfType<mlir::rlc::FunctionOp>().dump();
					assert(
							false && "found a template instantiation op surviving the "
											 "template instantiaion pass");
				}
				return mlir::WalkResult::advance();
			});
		}
	};
}	 // namespace mlir::rlc
