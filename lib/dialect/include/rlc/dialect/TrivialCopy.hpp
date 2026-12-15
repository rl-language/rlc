#pragma once

#include "rlc/dialect/Operations.hpp"

namespace mlir::rlc
{
	// An implicit same-type assignment remains callable until templates and
	// wrappers have resolved their overloads. It needs no exported symbol.
	inline constexpr llvm::StringLiteral trivialCopyAttr = "trivial_copy";

	inline bool isTrivialCopy(FunctionOp function)
	{
		return function->hasAttr(trivialCopyAttr);
	}
}
