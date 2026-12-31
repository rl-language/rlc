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
#pragma once

#include "mlir/IR/Location.h"
#include "mlir/IR/Operation.h"
#include "rlc/dialect/Operations.hpp"

namespace mlir::rlc
{
	// Where the text of an operation begins: on its annotation, such as @classes,
	// when it has one, which is on the line before.
	inline mlir::Location startWithAnnotation(mlir::Operation* op)
	{
		auto location = mlir::dyn_cast<mlir::FileLineColLoc>(op->getLoc());
		if (not location or location.getLine() == 0)
			return op->getLoc();
		if (not op->hasAttr("emit_classes") and
				not op->hasAttr(neverInlineAttrName))
			return location;
		return mlir::FileLineColLoc::get(
				location.getFilename(), location.getLine() - 1, 1);
	}
}	 // namespace mlir::rlc
