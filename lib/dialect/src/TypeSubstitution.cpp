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
#include "rlc/dialect/TypeSubstitution.hpp"

#include "mlir/IR/AttrTypeSubElements.h"

namespace
{
	using Replacement = std::optional<std::pair<mlir::Type, mlir::WalkResult>>;
}

mlir::rlc::TypeSubstitution::TypeSubstitution(
		mlir::TypeRange from, mlir::TypeRange to)
{
	assert(from.size() == to.size());
	for (auto [original, replacement] : llvm::zip(from, to))
		add(original, replacement);
}

void mlir::rlc::TypeSubstitution::add(mlir::Type from, mlir::Type to)
{
	replacements[from] = to;
	cache = std::make_shared<Cache>();
}

mlir::Type mlir::rlc::TypeSubstitution::lookup(mlir::Type type) const
{
	return replacements.lookup(type);
}

mlir::Type mlir::rlc::TypeSubstitution::apply(mlir::Type type)
{
	if (replacements.empty() or type == nullptr)
		return type;
	if (auto found = cache->find(type); found != cache->end())
		return found->second;

	// skipping the replacement keeps it from being substituted again
	auto result = type.replace([this](mlir::Type sub) -> Replacement {
		if (auto found = replacements.find(sub); found != replacements.end())
			return std::pair{ found->second, mlir::WalkResult::skip() };
		return std::nullopt;
	});
	(*cache)[type] = result;
	return result;
}

void mlir::rlc::TypeSubstitution::applyTo(mlir::Operation* op, bool nested)
{
	if (replacements.empty())
		return;
	mlir::AttrTypeReplacer replacer;
	replacer.addReplacement([this](mlir::Type sub) -> Replacement {
		if (auto found = replacements.find(sub); found != replacements.end())
			return std::pair{ found->second, mlir::WalkResult::skip() };
		return std::nullopt;
	});
	if (nested)
		replacer.recursivelyReplaceElementsIn(op, true, true, true);
	else
		replacer.replaceElementsIn(op, true, false, true);
}
