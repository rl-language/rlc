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
#include "rlc/dialect/Lifecycle.hpp"

#include "rlc/dialect/Operations.hpp"

namespace mlir::rlc
{
	mlir::Value findLifecycleFunction(
			ValueTable& table, llvm::StringRef name, mlir::TypeRange arguments)
	{
		OverloadResolver resolver(table);
		auto loc = mlir::UnknownLoc::get(arguments.front().getContext());
		auto overloads = resolver.findOverloads(loc, true, name, arguments);
		if (overloads.empty())
			return nullptr;
		return overloads.front();
	}

	bool isZeroInitializedScalar(mlir::Type type)
	{
		return isCopiedScalar(type) or mlir::isa<OwningPtrType>(type);
	}

	bool isCopiedScalar(mlir::Type type)
	{
		return mlir::isa<IntegerType, FloatType, BoolType>(type);
	}

	ImplicitInit implicitInitOf(mlir::Type type)
	{
		bool containsClass = mlir::isa<ClassType>(type);
		type.walk([&](ClassType) { containsClass = true; });
		if (not containsClass)
			return ImplicitInit::zero;
		if (mlir::isa<ClassType>(type))
			return ImplicitInit::members;
		if (mlir::isa<ArrayType>(type))
			return ImplicitInit::elements;
		if (mlir::isa<AlternativeType>(type))
			return ImplicitInit::firstMember;
		return ImplicitInit::none;
	}

	// An initializer like BInt.init only writes a default value which
	// assignment immediately overwrites. Calls and preconditions may
	// have observable effects, so keep the normal path for those.
	static bool onlySetsDefaults(FunctionOp init)
	{
		if (init.getBody().empty() || !init.getPrecondition().empty())
			return false;
		auto self = init.getBody().getArgument(0);
		return !init.getBody()
								.walk([&](mlir::Operation* op) {
									if (mlir::isa<
													ExpressionStatement,
													Yield,
													Constant,
													IntegerLiteralUse,
													MemberAccess>(op))
										return mlir::WalkResult::advance();
									if (mlir::isa<BuiltinAssignOp, ImplicitAssignOp>(op))
									{
										auto dest = op->getOperand(0).getDefiningOp<MemberAccess>();
										auto* value = op->getOperand(1).getDefiningOp();
										if (dest && dest.getValue() == self &&
												isCopiedScalar(dest.getType()) &&
												mlir::isa_and_nonnull<Constant, IntegerLiteralUse>(
														value))
											return mlir::WalkResult::advance();
									}
									return mlir::WalkResult::interrupt();
								})
								.wasInterrupted();
	}

	TrivialCopyAnalysis::TrivialCopyAnalysis(ModuleBuilder& builder)
			: resolver(builder.getSymbolTable())
	{
		for (auto value : builder.getSymbolTable().get("assign"))
			if (auto fun = value.getDefiningOp<FunctionOp>(); fun && isSynthetic(fun))
				implicitCopies.insert(fun.getArgumentTypes().front());
	}

	bool TrivialCopyAnalysis::isTrivial(mlir::Type type, bool activating)
	{
		auto& cache = activating ? activations : copies;
		auto found = cache.find(type);
		if (found != cache.end())
			return found->second;
		return cache[type] = compute(type, activating);
	}

	bool TrivialCopyAnalysis::compute(mlir::Type type, bool activating)
	{
		// string literals point to static data, nothing to own or release
		if (isCopiedScalar(type) or mlir::isa<StringLiteralType>(type))
			return true;
		if (auto array = mlir::dyn_cast<ArrayType>(type))
			return isTrivial(array.getUnderlying(), activating);
		if (!implicitCopies.contains(type))
			return false;

		auto loc = mlir::UnknownLoc::get(type.getContext());
		if (!resolver.findOverloads(loc, true, "drop", { type }).empty())
			return false;
		if (activating)
			for (auto method : resolver.findOverloads(loc, true, "init", { type }))
			{
				auto init = method.getDefiningOp<FunctionOp>();
				if (!init || (!isSynthetic(init) && !onlySetsDefaults(init)))
					return false;
			}

		if (auto cls = mlir::dyn_cast<ClassType>(type))
			return llvm::all_of(cls.getMembers(), [&](ClassFieldAttr field) {
				return isTrivial(field.getType(), activating);
			});
		if (auto alt = mlir::dyn_cast<AlternativeType>(type))
			return llvm::all_of(alt.getUnderlying(), [&](mlir::Type field) {
				return isTrivial(field, /*activating=*/true);
			});
		return false;
	}

	ImplicitCopy implicitCopyOf(
			mlir::Type target, mlir::Type source, TrivialCopyAnalysis& copies)
	{
		if (mlir::isa<AlternativeType>(target) and target != source)
			return copies.isTrivial(target) ? ImplicitCopy::activateMemberBytes
																			: ImplicitCopy::activateMember;
		if (copies.isTrivial(target))
			return ImplicitCopy::bytes;
		if (mlir::isa<ArrayType>(target))
			return ImplicitCopy::elements;
		if (mlir::isa<ClassType>(target))
			return ImplicitCopy::members;
		if (mlir::isa<AlternativeType>(target))
			return ImplicitCopy::alternative;
		// any other type without classes inside is copied bitwise
		assert(
				not target.walk([](ClassType) { return mlir::WalkResult::interrupt(); })
								.wasInterrupted() and
				"unexpected type in implicit assignment");
		return ImplicitCopy::bytes;
	}

	bool DestructorAnalysis::requiresDestructor(
			ValueTable& table, mlir::Type type)
	{
		if (auto iter = cache.find(type); iter != cache.end())
			return iter->second;

		bool result = false;
		// a call to a compile time function that depends on template parameters
		// is resolved when the template is instantiated, like the parameters
		if (mlir::isa<TemplateParameterType, TypeCallType>(type))
			result = true;
		else if (
				mlir::isa<
						TraitMetaType,
						VoidType,
						mlir::FunctionType,
						IntegerLiteralType,
						ValueLiteralType,
						OwningPtrType,
						ContextType,
						FrameType,
						StringLiteralType,
						IntegerType,
						FloatType,
						BoolType>(type))
			result = false;
		else if (auto alternative = mlir::dyn_cast<AlternativeType>(type))
			result = llvm::any_of(alternative.getUnderlying(), [&](mlir::Type field) {
				return requiresDestructor(table, field);
			});
		else if (auto array = mlir::dyn_cast<ArrayType>(type))
			result = requiresDestructor(table, array.getUnderlying());
		else if (auto cls = mlir::dyn_cast<ClassType>(type))
			result = findLifecycleFunction(table, "drop", { type }) != nullptr or
							 llvm::any_of(cls.getMembers(), [&](ClassFieldAttr field) {
								 return requiresDestructor(table, field.getType());
							 });
		else
		{
			type.dump();
			llvm_unreachable("unexpected type in destructor analysis");
		}

		cache[type] = result;
		return result;
	}
}	 // namespace mlir::rlc
