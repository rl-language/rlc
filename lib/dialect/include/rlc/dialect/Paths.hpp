#pragma once

#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/OverloadResolver.hpp"
#include "rlc/dialect/SymbolTable.h"

namespace mlir::rlc
{
	inline ClassType asPath(mlir::Type type)
	{
		auto cls = mlir::dyn_cast_if_present<ClassType>(type);
		return cls && cls.getName() == "Path" &&
									 !cls.getExplicitTemplateParameters().empty()
							 ? cls
							 : ClassType();
	}

	inline ClassType makePath(llvm::ArrayRef<mlir::Type> steps)
	{
		auto result =
				ClassType::getIdentified(steps.front().getContext(), "Path", steps);
		if (!result.isInitialized())
			(void) result.setBody({});
		return result;
	}

	// The type that has the fields, when a step is written with another name or
	// as the call of a function.
	inline mlir::Type ownerOfFields(mlir::Type type)
	{
		while (true)
		{
			if (auto frame = mlir::dyn_cast<FrameType>(type))
				type = frame.getUnderlying();
			else if (auto alias = mlir::dyn_cast<AliasType>(type))
				type = alias.getUnderlying();
			else if (auto call = mlir::dyn_cast<TypeCallType>(type);
							 call and call.getResult())
				type = call.getResult();
			else
				return type;
		}
	}

	// Keep the owner at every step so suffix matches retain the original
	// (absolute) index bindings, even when the owner occurs more than once.
	inline LogicalResult walkPath(
			ClassType path,
			Location loc,
			llvm::SmallVectorImpl<mlir::Type>& owners,
			ValueTable& symbols)
	{
		auto args = path.getExplicitTemplateParameters();
		owners.push_back(args.front());
		for (auto step : args.drop_front())
		{
			auto owner = ownerOfFields(owners.back());
			mlir::Type next;
			if (auto literal = mlir::dyn_cast<ValueLiteralType>(step))
			{
				auto name = mlir::dyn_cast<StringAttr>(literal.getValue());
				if (!name)
					return emitError(loc, "expected a field name in Path");
				if (auto cls = mlir::dyn_cast<ClassType>(owner);
						cls && cls.isInitialized())
					for (auto field : cls.getMembers())
						if (field.getName() == name.getValue())
							next = field.getType();
				if (!next)
					return emitError(loc) << "no field '" << name.getValue() << "' on "
																<< prettyType(owner);
			}
			else
			{
				if (auto array = mlir::dyn_cast<ArrayType>(owner))
					next = array.getUnderlying();
				else if (mlir::isa<ClassType>(owner))
				{
					OverloadResolver resolver(symbols);
					auto [fn, signature, ignored] = resolver.resolveInstance(
							loc,
							true,
							"get",
							{ owner, IntegerType::getInt64(owner.getContext()) });
					if (fn && signature && signature.getNumResults() == 1)
					{
						next = signature.getResult(0);
						if (auto ref = mlir::dyn_cast<ReferenceType>(next))
							next = ref.getUnderlying();
						if (mlir::isa<VoidType>(next))
							next = nullptr;
					}
				}
				if (!next)
					return emitError(loc)
								 << "cannot index " << prettyType(owner) << " in Path";
			}
			owners.push_back(next);
		}
		return success();
	}
}	 // namespace mlir::rlc
