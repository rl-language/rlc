#pragma once

#include "rlc/dialect/Operations.hpp"

namespace mlir::rlc
{
	// A member's first input is its unbound receiver. Template arguments
	// can be checked before signatures are resolved, while the receiver is
	// still the type use inserted by MemberFunctionsToRegularFunctionsPass.
	inline bool matchesFunctionReference(FunctionOp fun, NameLiteralAttr reference)
	{
		auto owner = reference.getQualifier().getValue();
		if (fun.getUnmangledName() != reference.getName().getValue())
			return false;
		if (owner.empty())
			return not fun.getIsMemberFunction();
		if (not fun.getIsMemberFunction() or fun.getFunctionType().getNumInputs() == 0)
			return false;
		auto receiver = fun.getFunctionType().getInput(0);
		if (auto use = mlir::dyn_cast<ScalarUseType>(receiver))
			return use.getReadType() == owner;
		auto cls = mlir::dyn_cast<ClassType>(receiver);
		return cls and cls.getName() == owner;
	}

	inline std::string functionReferenceName(NameLiteralAttr reference)
	{
		auto owner = reference.getQualifier().getValue();
		auto name = reference.getName().getValue();
		return owner.empty() ? name.str() : (owner + "::" + name).str();
	}
}
