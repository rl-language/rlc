#pragma once

#include "rlc/dialect/Operations.hpp"

namespace mlir::rlc
{
	// A trivial assignment remains callable until templates and
	// wrappers have resolved their overloads. It needs no exported symbol.
	inline constexpr llvm::StringLiteral trivialCopyAttr = "trivial_copy";

	inline bool isTrivialCopy(FunctionOp function)
	{
		return function->hasAttr(trivialCopyAttr);
	}
	// Only call for trivial assignments. A different source type identifies
	// the member whose payload and tag must be stored.
	inline std::optional<size_t> trivialCopyMemberIndex(mlir::FunctionType type)
	{
		if (type.getInput(0) == type.getInput(1))
			return std::nullopt;
		auto fields = mlir::cast<AlternativeType>(type.getInput(0)).getUnderlying();
		auto member = llvm::find(fields, type.getInput(1));
		assert(member != fields.end());
		return std::distance(fields.begin(), member);
	}
}
