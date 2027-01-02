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

#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/Support/LogicalResult.h"

// Action functions with template parameters. Given
//
// act<T> round(frm T phase) -> Round: ...
// act draft_round -> DraftRound = round<Draft>
//
// round is type checked once, with T unknown. The second line makes its copy
// draft_round, an ordinary action function that is type checked again with
// Draft in place of T. Round<Draft> and round<Draft>(x) are DraftRound and
// draft_round(x). Templates can name Round<T> and call round<T>(x), which
// stand for those of a copy once T is known.
namespace mlir::rlc
{
	class ActionFunction;
	class ActionInstance;
	class ActionTemplate;
	class ClassDeclaration;
	class ClassType;
	class FunctionOp;
	class ModuleBuilder;

	// Set on the declaration of Round, which has no members until round is type
	// checked.
	inline constexpr llvm::StringLiteral actionTemplateFrameAttr =
			"action_template_frame";

	// Set on the functions that stand for round<T>, its moves and its is_done
	// inside of templates.
	inline constexpr llvm::StringLiteral actionTemplatePartAttr =
			"action_template_part";

	// Set on the loops of a copy that lost a subaction statement, because what
	// it refers to is not an action.
	inline constexpr llvm::StringLiteral droppedSubActionAttr =
			"dropped_subaction";

	// Set on round<Draft>(x), which calls draft_round, to round.
	inline constexpr llvm::StringLiteral writtenCalleeAttr = "written_callee";

	// DraftRound from Round<Draft>, null when type is anything else.
	mlir::Type actionTemplateCopy(ClassType type);

	// Round<Draft> from DraftRound, cls itself when it is anything else.
	ClassType actionTemplateOriginal(ClassType cls);

	// Whether type is the frame of a template action function.
	bool isActionTemplateFrame(mlir::Type type);

	// Whether type is as Round<Bot>, when no line declares it.
	bool lacksActionTemplateCopy(mlir::Type type);
	void emitMissingActionTemplateCopy(mlir::Location location, ClassType type);
	// The same, from the signature of a function that should be of a copy.
	void emitMissingActionTemplateCopy(
			mlir::Location location, mlir::FunctionType signature);

	// Null if fun is not in a template action function.
	ActionTemplate getActionTemplate(ActionFunction fun);
	// The line that declares fun, null if it is not a copy.
	ActionInstance getActionInstance(ActionFunction fun);
	// The function declared by the line, null before it is made.
	ActionFunction getActionTemplateCopy(ActionInstance instance);
	ActionTemplate findActionTemplate(
			mlir::ModuleOp module, llvm::StringRef name);

	// Declares the frames of template action functions, and makes their copies.
	mlir::LogicalResult declareActionTemplates(mlir::ModuleOp module);

	// Resolves the arguments of the line, from when Round<Draft> is DraftRound.
	mlir::LogicalResult deduceActionInstance(
			mlir::ModuleOp module, ActionInstance instance);

	// In the current scope of builder, gives their meaning to the template
	// parameters fun was written with.
	void bindActionTemplateParameters(ActionFunction fun, ModuleBuilder& builder);

	// Resolves the template parameters of action.
	mlir::LogicalResult deduceActionTemplateParameters(
			ActionTemplate action, ModuleBuilder& builder);

	// Declares the function that stands for round<T> inside of templates, once
	// the signature of round is resolved.
	void declareActionTemplateFunction(ActionTemplate action);

	// Type checks template action functions, with their parameters unknown.
	mlir::LogicalResult typeCheckActionTemplates(mlir::ModuleOp module);

	// Why an argument of the line does not fit the trait asked for it.
	std::optional<std::string> unmetTraitOf(ActionInstance instance);

	// Checks that the arguments of copies implement the traits asked for.
	mlir::LogicalResult checkActionInstanceTraits(mlir::ModuleOp module);

	// Reports the types as Round<Bot> that no line declares, used in the
	// operations inside of root.
	mlir::LogicalResult checkActionTemplateCopies(mlir::Operation* root);

	// What part, declared with actionTemplatePartAttr, is when it has the given
	// signature, which has no template parameters. Null if there is no such
	// copy.
	mlir::Value resolveActionTemplatePart(
			FunctionOp part, mlir::FunctionType signature);
}	 // namespace mlir::rlc
