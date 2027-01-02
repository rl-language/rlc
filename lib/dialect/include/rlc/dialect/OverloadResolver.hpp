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

#include "rlc/dialect/SymbolTable.h"
#include "rlc/dialect/TypeSubstitution.hpp"

namespace mlir::rlc
{
	class TemplateParameterType;
	class OverloadResolver
	{
		public:
		OverloadResolver(
				ValueTable& symbolTable, mlir::Operation* errorEmitter = nullptr)
				: symbolTable(&symbolTable), errorEmitter(errorEmitter)
		{
		}

		// Only the lookup of a trait requirement can see private implementations
		// in other files. Ordinary calls use the default resolver.
		static OverloadResolver forTrait(ValueTable& table)
		{
			OverloadResolver resolver(table);
			resolver.traitLookup = true;
			return resolver;
		}

		// The call wrote template arguments, as Int in make<Int>(). Only the
		// templates they fit match, and the parameters that are not written are
		// deduced. Both arguments must outlive the resolver.
		void setTemplateArguments(
				llvm::ArrayRef<ShugarizedTypeAttr> arguments,
				RLCTypeConverter& converter)
		{
			written = arguments;
			this->converter = &converter;
		}

		// like find overload, except that if the found overload is a template, it
		// gets istantiated
		mlir::Value instantiateOverload(
				mlir::IRRewriter& rewriter,
				bool isMemberCall,
				mlir::Location loc,
				llvm::StringRef name,
				mlir::TypeRange arguments);

		mlir::Value findOverload(
				mlir::Location callPoint,
				bool isMemberCall,
				llvm::StringRef name,
				mlir::TypeRange arguments);

		// A function asked by a trait can be a member of the type or not. This
		// tells which one is used: the member, if there is no other.
		bool isTraitFunctionMember(
				mlir::Location callPoint,
				llvm::StringRef name,
				mlir::TypeRange arguments)
		{
			return findOverloads(callPoint, false, name, arguments).empty();
		}

		llvm::SmallVector<mlir::Value, 2> findOverloads(
				mlir::Location callPoint,
				bool isMemberCall,
				llvm::StringRef name,
				mlir::TypeRange arguments);

		mlir::LogicalResult deduceSubstitutions(
				mlir::Location callPoint,
				llvm::DenseMap<mlir::rlc::TemplateParameterType, mlir::Type>&
						substitutions,
				mlir::Type calleeArgument,
				mlir::Type callSiteArgument);

		// What a call refers to. function is null if there is none.
		struct Instance
		{
			mlir::Value function;
			// the type of the function when it is not a template
			mlir::FunctionType signature;
			// see template_arguments of TemplateInstantiationOp
			llvm::SmallVector<mlir::Type, 2> templateArguments;
		};
		// The instance of candidate that arguments call, which has a null
		// function if candidate does not accept them.
		Instance match(
				mlir::Location callPoint,
				mlir::Value candidate,
				mlir::TypeRange arguments);

		Instance resolveInstance(
				mlir::Location loc,
				bool isMemberCall,
				llvm::StringRef name,
				mlir::TypeRange arguments);

		// the replacements of the template parameters of generic that turn its
		// arguments and result into those of concrete, the signature of one of
		// its instantiations. templateArguments are those of the
		// TemplateInstantiationOp, and parameters what they are given to.
		TypeSubstitution deduceInstantiation(
				mlir::Location callPoint,
				mlir::FunctionType generic,
				mlir::FunctionType concrete,
				mlir::ArrayAttr parameters = nullptr,
				mlir::ArrayAttr templateArguments = nullptr);

		// The parameters that a call of function can write, without those of the
		// class of a method, which the object it is called on tells.
		static llvm::SmallVector<mlir::Type, 2> writableParameters(
				mlir::Value function);

		// if function must be instantiated to be called
		bool isTemplateFunction(mlir::Value function);

		private:
		bool traitLookup = false;

		// the values a call to name can refer to
		llvm::ArrayRef<mlir::Value> candidates(
				llvm::StringRef name, bool isMemberCall) const;

		using Deductions =
				llvm::DenseMap<mlir::rlc::TemplateParameterType, mlir::Type>;

		// what the written template arguments give to the parameters of
		// candidate, or nothing, after emitting an error, if they do not fit
		std::optional<Deductions> bindWritten(
				mlir::Location callPoint, mlir::Value candidate);

		// Emits the error of the written template arguments if it is why no
		// candidate matches.
		bool emitWrittenArgumentsError(
				mlir::Location callPoint, llvm::ArrayRef<mlir::Value> candidates,
				size_t argumentsCount);

		mlir::Value findBestMatch(
				mlir::ValueRange candidates, mlir::TypeRange arguments);

		ValueTable* symbolTable;
		mlir::Operation* errorEmitter;
		mlir::DenseMap<mlir::Type, bool> isTemplate;
		llvm::ArrayRef<ShugarizedTypeAttr> written;
		RLCTypeConverter* converter = nullptr;
	};

}	 // namespace mlir::rlc
