#pragma once

#include "rlc/dialect/Operations.hpp"

namespace mlir::rlc
{
	// Parallel field counts can depend on the concrete template arguments.
	mlir::LogicalResult lowerCheckedFields(ModuleBuilder& builder, mlir::Operation* op);
}
