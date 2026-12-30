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
#include "LowerForFields.hpp"
#include "TemplateArguments.hpp"
#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/TypeSwitch.h"
#include "mlir/IR/BuiltinDialect.h"
#include "mlir/IR/IRMapping.h"
#include "rlc/dialect/CompileTimeEvaluator.hpp"
#include "rlc/dialect/Lifecycle.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/TypeRequirements.hpp"
#include "rlc/dialect/TypeSubstitution.hpp"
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
		return true;
	}

	static void registerFunctionTypes(
			mlir::FunctionType t,
			llvm::MapVector<llvm::StringRef, llvm::SetVector<mlir::rlc::ClassType>>& out)
	{
		for (auto t : t.getInputs())
			if (auto casted = mlir::dyn_cast<mlir::rlc::ClassType>(t))
				out[casted.getName()].insert(casted);

		if (t.getNumResults() == 0)
			return;

		if (auto casted = mlir::dyn_cast<mlir::rlc::ClassType>(t.getResult(0)))
			out[casted.getName()].insert(casted);
	}

	static void collectAllTypesOnFunctionAndActions(
			mlir::ModuleOp op,
			llvm::MapVector<llvm::StringRef, llvm::SetVector<mlir::rlc::ClassType>>& out)
	{
		for (auto op : op.getOps<mlir::rlc::FunctionOp>())
			registerFunctionTypes(op.getType(), out);

		for (auto op : op.getOps<mlir::rlc::ActionFunction>())
			for (auto emittedFunction : op.getResultTypes())
				if (mlir::isa<mlir::FunctionType>(emittedFunction))
					registerFunctionTypes(
							mlir::cast<mlir::FunctionType>(emittedFunction), out);
	}

	static void instantiateStructDeclarationIfNeeded(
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
	}

	static void declareInstantiatedStructs(
			llvm::StringMap<mlir::rlc::ClassDeclaration>& originalDecls,
			llvm::DenseSet<mlir::Type>& alreadyDeclared,
			mlir::ModuleOp op)
	{
		llvm::MapVector<llvm::StringRef, llvm::SetVector<mlir::rlc::ClassType>>
				outwardExposedTemplateTypes;

		collectAllTypesOnFunctionAndActions(op, outwardExposedTemplateTypes);

		for (auto& pair : outwardExposedTemplateTypes)
			for (auto type : pair.second)
			{
				if (alreadyDeclared.contains(type))
					continue;
				// Path types are made by the compiler, with no declaration to
				// instantiate: their body is complete already.
				auto original = originalDecls.lookup(type.getName());
				if (not original)
					continue;
				instantiateStructDeclarationIfNeeded(op, type, original);
				alreadyDeclared.insert(type);
			}
	}

	struct InstantiateTemplatesPass
			: impl::InstantiateTemplatesPassBase<InstantiateTemplatesPass>
	{
		using impl::InstantiateTemplatesPassBase<
				InstantiateTemplatesPass>::InstantiateTemplatesPassBase;
		DestructorAnalysis destructorsCache;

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

			mlir::rlc::OverloadResolver resolver(symbolTable);
			rewriter.setInsertionPoint(op);
			size_t index = 0;
			for (auto result : trait.getResults())
				if (result != op.getInputTemplate())
					index++;
				else
					break;

			auto newInstantiation = resolver.instantiateOverload(
					rewriter,
					false,
					op.getLoc(),
					trait.getMetaType().getRequestedFunctionNames()[index],
					op.getType().getInputs());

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

		mlir::Value instantiate(
				mlir::rlc::ModuleBuilder& builder,
				mlir::IRRewriter& rewriter,
				mlir::rlc::ValueTable& symbolTable,
				mlir::rlc::TemplateInstantiationOp op)
		{
			if (isTemplateType(op.getInputTemplate().getType()).failed())
			{
				auto input = op.getInputTemplate();
				op.replaceAllUsesWith(input);
				op.erase();
				return input;
			}

			rewriter.setInsertionPoint(op.getInputTemplate().getDefiningOp());
			OverloadResolver resolver(builder.getSymbolTable());
			auto* clone = rewriter.clone(*op.getInputTemplate().getDefiningOp());

			resolver
					.deduceInstantiation(
							op.getLoc(), op.getInputTemplate().getType(), op.getType())
					.applyTo(clone);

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

			// not always a function: a template that calls another one contains an
			// instantiation, which can itself be instantiated further
			mlir::Value resolvedFunction = clone->getResult(0);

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
			lowerDestructors(destructorsCache, builder, clone);

			op.replaceAllUsesWith(resolvedFunction);

			return resolvedFunction;
		}

		struct AlreadyReplacedMapEntry
		{
			public:
			mlir::Operation* originalTemplate;
			mlir::Type instationationType;

			bool operator<(const AlreadyReplacedMapEntry& other) const
			{
				return std::pair{ originalTemplate,
													instationationType.getAsOpaquePointer() } <
							 std::pair{ other.originalTemplate,
													other.instationationType.getAsOpaquePointer() };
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

			bool replacedAtLeastOne = true;
			while (replacedAtLeastOne)
			{
				declareInstantiatedStructs(
						originalEntiDecl, alreadDeclared, getOperation());
				if (emitImplicitAssign(getOperation(), builder).failed())
					return signalPassFailure();
				emitImplicitInits(getOperation(), builder);
				// now, since they can call templates that nothing else uses, as the
				// drop of a vector that is a member of a template class
				emitImplicitDestructors(getOperation(), builder);
				replacedAtLeastOne = false;
				llvm::SmallVector<mlir::rlc::TemplateInstantiationOp, 4> ops;
				// compile time functions are only evaluated, never instantiated
				getOperation().walk<mlir::WalkOrder::PreOrder>(
						[&](mlir::Operation* current) {
							if (mlir::isa<mlir::rlc::CompileTimeFunctionOp>(current))
								return mlir::WalkResult::skip();
							auto op =
									mlir::dyn_cast<mlir::rlc::TemplateInstantiationOp>(current);
							if (op and isFullyDeterminedInstantiation(op))
								ops.push_back(op);
							return mlir::WalkResult::advance();
						});

				for (auto op : ops)
				{
					mlir::Value unwrappedInstantiation =
							replaceTraitInstantiationWithUnderlyingFunctionInstantiation(
									rewriter, builder.getSymbolTable(), op);
					if (op != unwrappedInstantiation.getDefiningOp())
					{
						auto casted = dyn_cast_or_null<mlir::rlc::TemplateInstantiationOp>(
								unwrappedInstantiation.getDefiningOp());
						if (casted)
							op = casted;
						else
							continue;
					}

					AlreadyReplacedMapEntry mapKey{ op.getInputTemplate().getDefiningOp(),
																					op.getType() };
					if (auto iter = alreadyReplaced.find(mapKey);
							iter != alreadyReplaced.end())
					{
						op.replaceAllUsesWith(iter->second);
						op.erase();
					}
					else
					{
						replacedAtLeastOne = true;
						auto newInstance =
								instantiate(builder, rewriter, builder.getSymbolTable(), op);
						alreadyReplaced[mapKey] = newInstance;
					}
				}
			}

			if (compileTimeEvaluationFailed)
				return signalPassFailure();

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
