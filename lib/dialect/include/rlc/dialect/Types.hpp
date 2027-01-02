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

#include "mlir/IR/DialectImplementation.h"
#include "mlir/IR/OpDefinition.h"
#include "mlir/IR/Operation.h"
#include "mlir/IR/TypeSupport.h"
#include "mlir/IR/Types.h"
#include "rlc/dialect/TypeInterfaces.hpp"

namespace mlir::rlc
{
	template<typename T>
	class SymbolTable;
}

namespace mlir::rlc
{
	// The value held by a ValueLiteralType. It is not a sub element of the type,
	// so that passes walking types do not meet the builtin types of its
	// attributes. Values never hold template parameters.
	struct ConstantValue
	{
		mlir::Attribute attribute;
		bool operator==(const ConstantValue& other) const
		{
			return attribute == other.attribute;
		}
	};
	inline llvm::hash_code hash_value(const ConstantValue& value)
	{
		return mlir::hash_value(value.attribute);
	}
}	 // namespace mlir::rlc

#define GET_TYPEDEF_CLASSES
#include "rlc/dialect/TypeStorage.hpp"
#include "rlc/dialect/Types.inc"

namespace mlir::rlc
{
	template<typename T>
	class SymbolTable;

	// a value used as a template argument, such as the 3 of Grid<3>, rather
	// than a type
	inline bool isLiteralType(mlir::Type type)
	{
		return mlir::isa<
				IntegerLiteralType,
				ValueLiteralType,
				UncheckedValueLiteralType>(type);
	}

	std::string mangledName(
			llvm::StringRef functionName,
			bool isMemberFunction,
			mlir::FunctionType type);

	std::string typeToMangled(mlir::Type t);

	std::string prettyType(mlir::Type type);

	// trait as it is written before a template parameter, as in Deck<Int> T
	std::string prettyTrait(TraitMetaType trait);

	// text, a type written on one line, broken over several lines when it
	// does not fit in width columns starting at column: the arguments of a
	// bracket go one per line, indented by four more than indent, until each
	// line fits
	std::string breakLongType(
			llvm::StringRef text,
			unsigned column,
			unsigned indent,
			unsigned width = 80);

	std::string prettyPrintFunctionTypeWithNameArgs(
			mlir::FunctionType fType, mlir::rlc::FunctionInfoAttr attr);

	class ClassType: public Type::TypeBase<
											 ClassType,
											 Type,
											 StructTypeStorage,
											 TypeTrait::IsMutable,
											 mlir::rlc::RLCSerializable::Trait,
											 mlir::rlc::Renemable::Trait>
	{
		public:
		/// Inherit base constructors.
		using Base::Base;

		static llvm::StringRef getMnemonic() { return name; }
		constexpr static const char *name = "class";

		/// Gets or creates an identified struct with the given name in the provided
		/// context. Note that unlike llvm::StructType::create, this function will
		/// _NOT_ rename a struct in case a struct with the same name already exists
		/// in the context. Instead, it will just return the existing struct,
		/// similarly to the rest of MLIR type ::get methods.
		static ClassType getIdentified(
				MLIRContext *context,
				StringRef name,
				ArrayRef<Type> explicitTemplateParameters);

		/// Gets the class that results from replacing types in another one. MLIR
		/// calls it.
		static ClassType get(
				MLIRContext *context, const StructTypeStorage::Key &key);

		/// Gets a new identified struct with the given body. The body _cannot_ be
		/// changed later. If a struct with the given name already exists, renames
		/// the struct by appending a `.` followed by a number to the name. Renaming
		/// happens even if the existing struct has the same body.
		static ClassType getNewIdentified(
				MLIRContext *context,
				StringRef name,
				ArrayRef<mlir::rlc::ClassFieldAttr> fields,
				ArrayRef<Type> explicitTemplateParameters);

		/// Set the body of an identified struct. Returns failure if the body could
		/// not be set, e.g. if the struct already has a body or if it was marked as
		/// intentionally opaque. This might happen in a multi-threaded context when
		/// a different thread modified the struct after it was created. Most
		/// callers are likely to assert this always succeeds, but it is possible to
		/// implement a local renaming scheme based on the result of this call.
		LogicalResult setBody(ArrayRef<mlir::rlc::ClassFieldAttr> fields);

		/// Checks if a struct is initialized.
		bool isInitialized() const;

		/// Returns the name of an identified struct.
		StringRef getName() const;

		/// Returns the list of element types contained in a non-opaque struct.
		ArrayRef<mlir::rlc::ClassFieldAttr> getMembers() const;
		ArrayRef<Type> getExplicitTemplateParameters() const;

		/// Verifies that the type about to be constructed is well-formed.
		static LogicalResult verify(
				function_ref<InFlightDiagnostic()> emitError, StructTypeStorage::Key &);
		static LogicalResult verify(
				function_ref<InFlightDiagnostic()> emitError, ArrayRef<Type> types);
		std::string mangledName();

		void walkImmediateSubElements(
				function_ref<void(Attribute)> walkAttrsFn,
				function_ref<void(Type)> walkTypesFn) const;

		static Type parse(AsmParser &parser);

		Type print(AsmPrinter &p) const;

		void rlc_serialize(
				llvm::raw_ostream &OS,
				const mlir::rlc::SerializationContext &ctx) const;

		mlir::Type rename(llvm::StringRef newName) const;

		llvm::SmallVector<mlir::Type, 4> getMemberTypes()
		{
			llvm::SmallVector<mlir::Type, 4> toReturn;
			toReturn.reserve(getMembers().size());
			for (auto member : getMembers())
				toReturn.push_back(member.getType());
			return toReturn;
		}

		llvm::SmallVector<llvm::StringRef, 4> getMemberNames()
		{
			llvm::SmallVector<llvm::StringRef, 4> toReturn;
			toReturn.reserve(getMembers().size());
			for (auto member : getMembers())
				toReturn.push_back(member.getName());
			return toReturn;
		}
	};

	mlir::LogicalResult isTemplateType(mlir::Type type);
	mlir::LogicalResult isTemplateType(
			mlir::Type type, mlir::DenseMap<mlir::Type, bool> &table);

	mlir::Type decayCtxFrmType(mlir::Type);

	// true if the type still contains parts written by the user that the type
	// checker has not resolved yet, such as names of types.
	bool isUnresolvedType(mlir::Type type);

	mlir::FunctionType replaceTemplateParameter(
			mlir::FunctionType original,
			mlir::rlc::TemplateParameterType toReplace,
			mlir::Type replacement);

	mlir::LogicalResult returnsVoid(mlir::FunctionType type);

}	 // namespace mlir::rlc
	 //
