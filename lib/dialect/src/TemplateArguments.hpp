#pragma once

#include "rlc/dialect/Types.hpp"

namespace mlir::rlc
{
	inline bool isPackParameter(mlir::Type type)
	{
		auto parameter = mlir::dyn_cast<TemplateParameterType>(type);
		return parameter && parameter.getIsPack();
	}

	// A class has already bound its template arguments. Only a bare pack in
	// a scalar position (including e.g. T[3]) is invalid here.
	inline bool hasUnexpandedPack(mlir::Type type)
	{
		if (mlir::isa<ClassType, PackExpansionType>(type))
			return false;
		if (isPackParameter(type))
			return true;
		bool found = false;
		type.walkImmediateSubElements(
				[](mlir::Attribute) {},
				[&](mlir::Type inner) { found |= hasUnexpandedPack(inner); });
		return found;
	}

	// Indices after an expansion depend on its length. Resolve these by
	// name once the class is concrete, in native and interpreted functions.
	inline size_t concreteMemberIndex(
			mlir::Operation* access, mlir::Type type, size_t index)
	{
		auto name = access->getAttrOfType<mlir::StringAttr>("after_pack");
		if (!name)
			return index;
		auto members = mlir::cast<ClassType>(type).getMembers();
		for (auto [i, field] : llvm::enumerate(members))
			if (field.getName() == name.getValue())
				return i;
		llvm_unreachable("missing field after pack substitution");
	}

	// Explicit instantiation and deduction both bind a trailing pack to one
	// substitution. A forwarded parameter remains symbolic until the outer
	// template is instantiated.
	inline bool bindTemplateArguments(
			llvm::ArrayRef<mlir::Type> parameters,
			mlir::TypeRange arguments,
			llvm::SmallVectorImpl<mlir::Type>& bindings)
	{
		bool variadic = !parameters.empty() && isPackParameter(parameters.back());
		size_t fixed = parameters.size() - variadic;
		if (arguments.size() < fixed || (!variadic && arguments.size() != fixed))
			return false;
		for (auto argument : arguments.take_front(fixed))
		{
			if (mlir::isa<TypePackType, PackExpansionType>(argument) ||
					isPackParameter(argument))
				return false;
			bindings.push_back(argument);
		}
		if (!variadic)
			return true;
		auto tail = arguments.drop_front(fixed);
		if (tail.size() == 1 &&
				(mlir::isa<TypePackType, PackExpansionType>(tail.front()) ||
				 isPackParameter(tail.front())))
		{
			bindings.push_back(tail.front());
			return true;
		}
		for (auto argument : tail)
			if (mlir::isa<TypePackType, PackExpansionType>(argument) ||
					isPackParameter(argument))
				return false;
		bindings.push_back(
				TypePackType::get(
						parameters.back().getContext(), llvm::to_vector(tail)));
		return true;
	}
}	 // namespace mlir::rlc
