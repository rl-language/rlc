/*
Copyright 2025 Massimo Fioravanti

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
#include <set>

#include "Annotations.hpp"
#include "TemplateArguments.hpp"

#include "llvm/ADT/StringExtras.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/IRMapping.h"
#include "mlir/IR/OpDefinition.h"
#include "rlc/dialect/TypeRequirements.hpp"
#include "rlc/dialect/ActionLiveness.hpp"
#include "rlc/dialect/TemplateActions.hpp"
#include "rlc/dialect/Dialect.h"
#include "rlc/dialect/Interfaces.hpp"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/ValueLiterals.hpp"
#include "rlc/utils/IRange.hpp"

namespace
{
	void replace_all(
			std::string& s,
			std::string const& toReplace,
			std::string const& replaceWith)
	{
		std::string buf;
		std::size_t pos = 0;
		std::size_t prevPos;

		// Reserves rough estimate of final size of string.
		buf.reserve(s.size());

		while (true)
		{
			prevPos = pos;
			pos = s.find(toReplace, pos);
			if (pos == std::string::npos)
				break;
			buf.append(s, prevPos, pos - prevPos);
			buf += replaceWith;
			pos += toReplace.size();
		}

		buf.append(s, prevPos, s.size() - prevPos);
		s.swap(buf);
	}
	void serializeTypeOnOneLine(
			mlir::Type type,
			llvm::raw_ostream& OS,
			mlir::rlc::SerializationContext& ctx);

	void serializeType(
			mlir::Type type,
			llvm::raw_ostream& OS,
			mlir::rlc::SerializationContext& ctx)
	{
		auto column = ctx.columnOf(OS);
		if (not column)
			return serializeTypeOnOneLine(type, OS, ctx);
		std::string text;
		llvm::raw_string_ostream line(text);
		serializeTypeOnOneLine(type, line, ctx);
		OS << mlir::rlc::breakLongType(text, *column, ctx.getIndentWidth());
	}

	void serializeTypeOnOneLine(
			mlir::Type type,
			llvm::raw_ostream& OS,
			mlir::rlc::SerializationContext& ctx)
	{
		// Void can be written explicitly in a reflected return type check.
		if (mlir::isa<mlir::rlc::VoidType>(type))
		{
			OS << "Void";
			return;
		}
		if (auto frame = mlir::dyn_cast<mlir::rlc::FrameType>(type))
		{
			OS << "frm ";
			serializeTypeOnOneLine(frame.getUnderlying(), OS, ctx);
			return;
		}
		if (auto context = mlir::dyn_cast<mlir::rlc::ContextType>(type))
		{
			OS << "ctx ";
			serializeTypeOnOneLine(context.getUnderlying(), OS, ctx);
			return;
		}
		if (auto casted = dyn_cast<mlir::rlc::TemplateParameterType>(type))
		{
			if (casted.getName().starts_with("TraitType"))
				OS << casted.getName().drop_front(9);
			else
				OS << casted.getName();
			return;
		}
		if (auto casted = dyn_cast<mlir::rlc::RLCSerializable>(type))
		{
			casted.rlc_serialize(OS, ctx);
			return;
		}
		type.dump();
		abort();
	}

	// The type as the user wrote it, when it is known and type checked, so that
	// aliases and calls to compile time functions are preserved.
	mlir::Type writtenType(
			mlir::rlc::ShugarizedTypeAttr shugarized, mlir::Type checked)
	{
		if (shugarized == nullptr or
				mlir::rlc::isUnresolvedType(shugarized.getType()) or
				not mlir::isa<mlir::rlc::RLCSerializable>(shugarized.getType()))
			return mlir::rlc::withWrittenLiterals(
					shugarized ? shugarized.getWritten() : mlir::Type(), checked);
		return shugarized.getDisplayType();
	}

	void serializeCommentOrNewLine(mlir::Operation* op, llvm::raw_ostream& OS)
	{
		if (auto comment = mlir::rlc::getComment(op); !comment.empty())
		{
			OS << " #" << comment;
			return;
		}
		OS << "\n";
	}

	void serializeTypeDecl(
			mlir::Type type,
			llvm::raw_ostream& OS,
			mlir::rlc::SerializationContext& ctx,
			// a class keeps the traits of its parameters out of their types
			llvm::StringRef trait = "",
			// the operation that declares the parameters in declared
			mlir::Operation* owner = nullptr,
			mlir::ArrayAttr declared = nullptr)
	{
		std::string withArguments;
		if (auto casted = dyn_cast<mlir::rlc::TemplateParameterType>(type))
		{
			if (auto checked = casted.getTrait())
			{
				auto written = owner ? owner->getAttrOfType<mlir::ArrayAttr>(
																	 mlir::rlc::writtenTraitsAttr)
														 : mlir::ArrayAttr();
				if (written)
					for (auto [parameter, shown] : llvm::zip(declared, written))
						if (auto asType = mlir::dyn_cast<mlir::TypeAttr>(shown);
								asType and
								mlir::cast<mlir::TypeAttr>(parameter).getValue() == type)
							checked = mlir::cast<mlir::rlc::TraitMetaType>(asType.getValue());
				trait = withArguments = mlir::rlc::prettyTrait(checked);
			}
			if (not trait.empty())
			{
				OS << trait << (casted.getIsPack() ? "... " : " ");
				serializeType(type, OS, ctx);
				return;
			}
			if (casted.isValueParameter())
			{
				if (mlir::isa<mlir::FunctionType>(casted.getValueType()))
					OS << "Function";
				else
					serializeType(casted.getValueType(), OS, ctx);
				OS << " ";
			}
		}

		serializeType(type, OS, ctx);
		if (auto t = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(type);
				t && t.getIsPack())
			OS << "...";
	}

	bool areConsecutive(mlir::Location l, mlir::Location r)
	{
		auto first = mlir::dyn_cast<mlir::FileLineColLoc>(l);
		auto second = mlir::dyn_cast<mlir::FileLineColLoc>(r);
		if (not first or not second)
			return false;
		return first.getLine() + 1 == second.getLine() or
					 first.getLine() == second.getLine();
	}

	// The last line of what is written inside op, which may start many lines
	// before the next operation.
	mlir::Location getEndLocation(mlir::Operation* op)
	{
		auto end = mlir::dyn_cast<mlir::FileLineColLoc>(op->getLoc());
		if (not end)
			return op->getLoc();
		op->walk([&](mlir::Operation* nested) {
			// The end of a block is located at what follows it. The one of an
			// expression or of the requirements of an action is on its last line.
			if (mlir::isa<mlir::rlc::Yield>(nested) and
					not mlir::isa<
							mlir::rlc::ExpressionStatement,
							mlir::rlc::ActionStatement>(nested->getParentOp()))
				return;
			auto loc = mlir::dyn_cast<mlir::FileLineColLoc>(nested->getLoc());
			if (loc and loc.getFilename() == end.getFilename() and
					loc.getLine() > end.getLine())
				end = loc;
		});
		return end;
	}

	// if the user wrote op, instead of the compiler
	bool isWritten(mlir::Operation& op)
	{
		return not mlir::isa<
							 mlir::rlc::Yield,
							 mlir::rlc::TemplateInstantiationOp,
							 mlir::rlc::IsOp,
							 mlir::rlc::StorageCast,
							 mlir::rlc::ValueUpcastOp>(op) and
					 not op.hasAttr("synthetic");
	}

	void serializeBlock(
			mlir::Block& block,
			llvm::raw_ostream& OS,
			mlir::rlc::SerializationContext& ctx,
			bool separateObjects)
	{
		for (auto& op : block.getOperations())
		{
			if (not isWritten(op))
				continue;
			auto casted = mlir::dyn_cast<mlir::rlc::Serializable>(op);
			if (not casted)
			{
				op.dump();
				op.getLoc().dump();
				abort();
			}
			casted.serialize(OS, ctx);
			if (not separateObjects)
				continue;
			auto* next = op.getNextNode();
			while (next != nullptr and not isWritten(*next))
				next = next->getNextNode();
			if (next != nullptr and
					not areConsecutive(
							getEndLocation(&op), mlir::rlc::startWithAnnotation(next)))
				OS << "\n";
		}
	}

	void serializeExpression(
			mlir::Operation* op,
			llvm::raw_ostream& OS,
			mlir::rlc::SerializationContext& ctx)
	{
		auto casted = mlir::dyn_cast<mlir::rlc::Serializable>(op);
		if (not casted)
		{
			op->dump();
			abort();
		}
		casted.serialize(OS, ctx);
	}
	void serializeExpression(
			mlir::Value value,
			llvm::raw_ostream& OS,
			mlir::rlc::SerializationContext& ctx)
	{
		// if is a block argument
		if (value.getDefiningOp() == nullptr)
		{
			auto blockArguments = value.getParentBlock()->getArguments();
			auto argIndex = std::distance(
					blockArguments.begin(), llvm::find(blockArguments, value));

			auto* op = value.getParentRegion()->getParentOp();
			if (auto casted = mlir::dyn_cast<mlir::rlc::FunctionOp>(op))
				OS << casted.getInfo().getArguments()[argIndex].getName();
			else if (auto casted = mlir::dyn_cast<mlir::rlc::ActionFunction>(op))
				OS << casted.getInfo().getArguments()[argIndex].getName();
			else if (
					auto casted = mlir::dyn_cast<mlir::rlc::CompileTimeFunctionOp>(op))
				OS << casted.getInfo().getArguments()[argIndex].getName();
			else if (auto casted = mlir::dyn_cast<mlir::rlc::ForFieldStatement>(op))
				OS << mlir::dyn_cast<mlir::StringAttr>(casted.getNames()[argIndex])
									.getValue();
			else if (auto casted = mlir::dyn_cast<mlir::rlc::ActionStatement>(op))
				OS << casted.getInfo().getArguments()[argIndex].getName();
			else
				abort();

			return;
		}
		if (auto stm = mlir::dyn_cast<mlir::rlc::DeclarationStatement>(
						value.getDefiningOp()))
		{
			OS << stm.getSymName();
			return;
		}
		if (auto stmt =
						mlir::dyn_cast<mlir::rlc::TraitDefinition>(value.getDefiningOp()))
		{
			auto iter = llvm::find(stmt.getResults(), value);
			auto functionName =
					stmt.getMetaType().getRequestedFunctionNames()[std::distance(
							stmt.getResult().begin(), iter)];
			OS << mlir::cast<mlir::StringAttr>(functionName).getValue();
			return;
		}
		if (auto stm =
						mlir::dyn_cast<mlir::rlc::ConstantGlobalOp>(value.getDefiningOp()))
		{
			OS << stm.getName();
			return;
		}
		if (auto stm =
						mlir::dyn_cast<mlir::rlc::ForLoopVarDeclOp>(value.getDefiningOp()))
		{
			OS << stm.getName();
			return;
		}
		if (auto stm = mlir::dyn_cast<mlir::rlc::FunctionOp>(value.getDefiningOp()))
		{
			OS << stm.getUnmangledName();
			return;
		}
		if (auto stmt =
						mlir::dyn_cast<mlir::rlc::ActionStatement>(value.getDefiningOp()))
		{
			auto iter = llvm::find(stmt.getResults(), value);
			assert(iter != stmt.getResults().end());

			OS << stmt.getDeclaredNames()[std::distance(
					stmt.getResults().begin(), iter)];
			return;
		}
		if (auto acf =
						mlir::dyn_cast<mlir::rlc::ActionFunction>(value.getDefiningOp()))
		{
			if (value == acf.getResult())
			{
				OS << acf.getUnmangledName();
			}
			else if (value == acf.getIsDoneFunction())
			{
				OS << "is_done";
			}
			else
			{
				OS << mlir::cast<mlir::rlc::ActionStatement>(
									ctx.getBuilder()
											.actionFunctionValueToActionStatement(value)
											.front())
									.getName();
			}

			return;
		}
		auto casted =
				mlir::dyn_cast<mlir::rlc::Serializable>(value.getDefiningOp());
		if (not casted)
		{
			value.dump();
			value.getLoc().dump();
			llvm::outs().flush();
			abort();
		}
		casted.serialize(OS, ctx);
	}

	// Writes the requirements between braces, one per line if they do not fit
	// in one.
	void serializeRequirements(
			mlir::Region& precondition,
			llvm::raw_ostream& OS,
			mlir::rlc::SerializationContext& ctx)
	{
		if (precondition.empty())
			return;
		auto terminator =
				mlir::cast<mlir::rlc::Yield>(precondition.front().back());
		if (terminator.getArguments().empty())
			return;

		llvm::SmallVector<std::string, 4> requirements;
		auto add = [&](mlir::Value requirement) {
			std::string text;
			llvm::raw_string_ostream stream(text);
			serializeExpression(requirement, stream, ctx);
			requirements.push_back(std::move(text));
		};
		auto yielded = [](mlir::Region& region) {
			return mlir::cast<mlir::rlc::Yield>(region.front().getTerminator())
					.getArguments()[0];
		};
		mlir::Value last = terminator.getArguments()[0];
		while (auto both = last.getDefiningOp<mlir::rlc::ShortCircuitingAnd>())
		{
			add(yielded(both.getLhs()));
			last = yielded(both.getRhs());
		}
		add(last);

		auto line = " { " + llvm::join(requirements, ", ") + " }";
		constexpr size_t maxLineWidth = 100;
		// one more for the colon
		if (requirements.size() == 1 or
				ctx.columnOf(OS).value_or(0) + line.size() + 1 <= maxLineWidth)
		{
			OS << line;
			return;
		}

		std::string margin(ctx.getIndentWidth(), ' ');
		OS << " {\n"
			 << margin << "    " << llvm::join(requirements, ",\n" + margin + "    ")
			 << "\n"
			 << margin << "}";
	}
}	 // namespace
	 //
	 //
void mlir::rlc::ValueUpcastOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getInput(), OS, ctx);
}

void mlir::rlc::Comment::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << "#" << getText();
}

void mlir::rlc::BitNotOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "~";
	serializeExpression(getOperand(), OS, ctx);
}

void mlir::rlc::BitOrOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " | ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::RightShiftOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " >> ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::LeftShiftOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " << ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::BitXorOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " ^ ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::BitAndOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " & ";
	serializeExpression(getRhs(), OS, ctx);
}

static void serializeStringLiteral(llvm::raw_ostream& OS, std::string str)
{
	OS << "\"";
	for (char c : str)
	{
		switch (c)
		{
			case '"':
				OS << "\\\"";
				break;
			case '\\':
				OS << "\\\\";
				break;
			case '\n':
				OS << "\\n";
				break;
			case '\t':
				OS << "\\t";
				break;
			case '\0':
				OS << "\\0";
				break;
			default:
				OS << c;
		}
	}
	OS << "\"";
}

void mlir::rlc::StringLiteralOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeStringLiteral(OS, getValue().str());
}

void mlir::rlc::AsByteArrayOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "__builtin_to_array(";
	serializeExpression(getLhs(), OS, ctx);
	OS << ")";
}

void mlir::rlc::BracketsOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "(";
	serializeExpression(getInput(), OS, ctx);
	OS << ")";
}

void mlir::rlc::BuiltinMangledNameOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "__builtin_mangled_name(";
	serializeExpression(getValue(), OS, ctx);
	OS << ")";
}

void mlir::rlc::FromByteArrayOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "__builtin_from_array";
	OS << "<";
	serializeType(getType(), OS, ctx);
	OS << ">(";
	serializeExpression(getLhs(), OS, ctx);
	OS << ")";
}

void mlir::rlc::IsAlternativeTypeOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getInput(), OS, ctx);
	OS << " is Alternative";
}

void mlir::rlc::EnumFieldExpressionOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << prettyType(getType());
	OS << " " << getName() << " = ";

	auto yield = mlir::cast<mlir::rlc::Yield>(getBody().front().getTerminator());
	serializeExpression(yield.getArguments()[0], OS, ctx);
	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::EnumFieldDeclarationOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << getName();
	if (getBody().empty())
	{
		serializeCommentOrNewLine(getOperation(), OS);
		return;
	}

	OS << ":";
	serializeCommentOrNewLine(getOperation(), OS);
	auto _ = ctx.increaseIndent();
	serializeBlock(getBody().front(), OS, ctx, true);
}

void mlir::rlc::EnumDeclarationOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "enum " << getName() << ":";
	serializeCommentOrNewLine(getOperation(), OS);
	auto _ = ctx.increaseIndent();

	serializeBlock(getBody().front(), OS, ctx, true);
}

void mlir::rlc::TraitDefinition::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	// trait template names are prefixed with TraitType + $TraitName to make them
	// unique, we have to dtop that here
	OS << "trait<";
	for (auto tArg : llvm::drop_end(getMetaType().getTemplateParameters()))
	{
		serializeTypeDecl(tArg, OS, ctx);
		OS << ", ";
	}

	serializeTypeDecl(getMetaType().getTemplateParameters().back(), OS, ctx);
	OS << "> " << getMetaType().getName() << ":";
	auto indent = ctx.increaseIndent();
	serializeCommentOrNewLine(getOperation(), OS);

	// absent in the traits generated by actions
	auto parameters =
			getOperation()->getAttrOfType<mlir::ArrayAttr>("function_parameters");
	for (auto [index, type, name, argNames] : llvm::enumerate(
					 getMetaType().getRequestedFunctionTypes(),
					 getMetaType().getRequestedFunctionNames(),
					 getMetaType().getRequestedFunctionArgNames()))
	{
		ctx.indent(OS);
		OS << "fun";
		if (auto own = parameters ? mlir::cast<mlir::ArrayAttr>(parameters[index])
															: mlir::ArrayAttr();
				own and not own.empty())
		{
			OS << "<";
			llvm::interleaveComma(own, OS, [&](mlir::Attribute parameter) {
				serializeTypeDecl(
						mlir::cast<mlir::TypeAttr>(parameter).getValue(), OS, ctx);
			});
			OS << ">";
		}
		OS << " " << name.getValue() << "(";
		size_t i = 0;
		for (auto [argType, argName] : llvm::zip(type.getInputs(), argNames))
		{
			serializeType(argType, OS, ctx);
			OS << " " << mlir::cast<mlir::StringAttr>(argName).getValue();
			if (++i != argNames.size())
				OS << ", ";
		}
		OS << ")";

		if (returnsVoid(type).failed())
		{
			OS << " -> ";
			serializeType(type.getResult(0), OS, ctx);
		}

		OS << "\n";
	}
}

// those written in a call or in the declaration of a copy of an action
static void serializeTemplateArguments(
		llvm::ArrayRef<mlir::rlc::ShugarizedTypeAttr> arguments,
		llvm::raw_ostream& OS,
		mlir::rlc::SerializationContext& ctx)
{
	OS << "<";
	llvm::interleaveComma(
			arguments, OS, [&](mlir::rlc::ShugarizedTypeAttr argument) {
				auto type = argument.getDisplayType();
				// the empty pack of f<>()
				if (mlir::isa<mlir::rlc::TypePackType>(type))
					return;
				serializeType(type, OS, ctx);
				if (mlir::rlc::isPackParameter(type))
					OS << "...";
			});
	OS << ">";
}

void mlir::rlc::CallOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	if (getOperation()->hasAttr("array_access_syntax"))
	{
		serializeExpression(getArgs()[0], OS, ctx);
		OS << "[";
		serializeExpression(getArgs()[1], OS, ctx);
		OS << "]";
		return;
	}
	if (getOperation()->hasAttr("validator_syntax"))
	{
		serializeExpression(getArgs()[0], OS, ctx);
		return;
	}
	if (getOperation()->hasAttr("post_fix_call"))
	{
		serializeExpression(getArgs()[0], OS, ctx);
		serializeExpression(getCallee(), OS, ctx);
		return;
	}
	if (getOperation()->hasAttr("infix_syntax"))
	{
		if (getArgs().size() == 2)
		{
			serializeExpression(getArgs()[0], OS, ctx);
		}
		OS << mlir::cast<mlir::StringAttr>(getOperation()->getAttr("infix_syntax"))
							.getValue();
		serializeExpression(getArgs()[1], OS, ctx);
		return;
	}
	auto callee = getCallee();
	if (auto casted =
					mlir::dyn_cast_or_null<mlir::rlc::CanOp>(getCallee().getDefiningOp()))
	{
		callee = casted.getCallee();
		OS << "can ";
	}
	if (getIsMemberCall())
	{
		serializeExpression(getArgs().front(), OS, ctx);

		OS << ".";
	}

	if (auto written =
					getOperation()->getAttrOfType<mlir::StringAttr>(writtenCalleeAttr))
		OS << written.getValue();
	else
		serializeExpression(callee, OS, ctx);
	if (auto arguments = getShugarizedTypes(); not arguments.empty())
		serializeTemplateArguments(arguments, OS, ctx);
	OS << "(";
	size_t i = getIsMemberCall();
	for (auto arg : llvm::drop_begin(getArgs(), getIsMemberCall()))
	{
		serializeExpression(arg, OS, ctx);
		if (i + 1 != getArgs().size())
			OS << ", ";
		i++;
	}
	OS << ")";
}

void mlir::rlc::MemberAccess::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getValue(), OS, ctx);
	auto type = mlir::cast<mlir::rlc::ClassType>(getValue().getType());
	auto memberName = type.getMemberNames()[getMemberIndex()];
	OS << "." << memberName;
}

void mlir::rlc::ImplicitAssignOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " = ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::Constant::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	if (not getConstantAsWritten().empty())
	{
		OS << getConstantAsWritten();
		return;
	}
	if (auto casted = mlir::dyn_cast<mlir::IntegerAttr>(getValue()))
	{
		auto typeCasted = mlir::cast<mlir::IntegerType>(casted.getType());
		if (typeCasted.getWidth() != 1)
		{
			OS << casted.getValue();
		}
		else
		{
			OS << (casted.getValue() == 0 ? "false" : "true");
		}
	}
	else if (auto casted = mlir::dyn_cast<mlir::FloatAttr>(getValue()))
		OS << casted.getValue();
	else
	{
		abort();
	}
}
void mlir::rlc::SubOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " - ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::ClassFieldDeclaration::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	auto type = getDeclaration().getShugarizedType().getType();
	if (auto expansion = mlir::dyn_cast<mlir::rlc::PackExpansionType>(type))
	{
		serializeType(expansion.getPattern(), OS, ctx);
		OS << " " << getDeclaration().getName() << "...";
	}
	else
	{
		serializeType(type, OS, ctx);
		OS << " " << getDeclaration().getName();
	}
	serializeCommentOrNewLine(getOperation(), OS);
}
void mlir::rlc::ClassDeclaration::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	auto type = mlir::cast<mlir::rlc::ClassType>(getResult().getType());
	OS << "cls";
	if (not type.getExplicitTemplateParameters().empty())
	{
		OS << "<";
		llvm::interleaveComma(
				type.getExplicitTemplateParameters(), OS, [&](mlir::Type parameter) {
					serializeTypeDecl(
							parameter, OS, ctx, requiredTrait(type, parameter));
				});
		OS << ">";
	}

	OS << " " << type.getName() << ":";

	serializeCommentOrNewLine(getOperation(), OS);

	auto _ = ctx.increaseIndent();
	if (getBody().front().empty())
	{
		ctx.indent(OS);
		OS << "pass\n";
		return;
	}
	serializeBlock(getBody().front(), OS, ctx, true);
}

void mlir::rlc::CastOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	// casts to builtin types are writte as the original type in lowercase
	llvm::printLowerCase(prettyType(getType()), OS);
	OS << "(";
	serializeExpression(getLhs(), OS, ctx);
	OS << ")";
}

void mlir::rlc::DeclarationStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	auto terminator = mlir::cast<mlir::rlc::Yield>(getBody().front().back());

	// if the var decl immediatelly retruns a construct, it was in the form let
	// var : Type
	auto construct = mlir::dyn_cast_or_null<mlir::rlc::ConstructOp>(
			terminator.getArguments()[0].getDefiningOp());
	// if the construct is used in a implict assign, the right hand of the assign
	// is the real guy to serialize
	mlir::rlc::ImplicitAssignOp assign = nullptr;
	if (construct)
		for (auto user : construct.getResult().getUsers())
			if (auto casted = mlir::dyn_cast<mlir::rlc::ImplicitAssignOp>(user))
				assign = casted;

	assert(terminator.getArguments().size() == 1);
	if (mlir::isa<mlir::rlc::FrameType>(getType()))
	{
		OS << "frm ";
	}
	// compile time functions only have value declarations
	else if (
			isReference() and
			not getOperation()->getParentOfType<mlir::rlc::CompileTimeFunctionOp>())
	{
		OS << "ref ";
	}
	else
	{
		OS << "let ";
	}
	OS << getSymName();
	if (assign != nullptr)
	{
		OS << " = ";
		serializeExpression(assign.getRhs(), OS, ctx);
	}
	else if (construct == nullptr)
	{
		OS << " = ";
		serializeExpression(terminator.getArguments().front(), OS, ctx);
	}
	else
	{
		OS << " : ";
		serializeType(construct.getShugarizedType().value().getDisplayType(), OS, ctx);
	}
	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::ArrayAccess::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getValue(), OS, ctx);
	OS << "[";
	serializeExpression(getMemberIndex(), OS, ctx);
	OS << "]";
}

void mlir::rlc::DestroyOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "__builtin_destroy_do_not_use";
	OS << "(";
	serializeExpression(getValue(), OS, ctx);
	OS << ")";
}

void mlir::rlc::InplaceInitializeOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "__builtin_construct_do_not_use";
	OS << "(";
	serializeExpression(getValue(), OS, ctx);
	OS << ")";
}

void mlir::rlc::ValueLiteralUse::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeType(getInputType(), OS, ctx);
}

void mlir::rlc::IntegerLiteralUse::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeType(getInputType(), OS, ctx);
}

void mlir::rlc::AssertOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "assert(";
	serializeExpression(getAssertion(), OS, ctx);
	OS << ", ";
	serializeStringLiteral(OS, getMessage().str());
	OS << ")";
}

void mlir::rlc::TemplateInstantiationOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getInputTemplate(), OS, ctx);
}

void mlir::rlc::FreeOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "__builtin_free_do_not_use(";
	serializeExpression(getArgument(), OS, ctx);
	OS << ")";
}

void mlir::rlc::MallocOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "__builtin_malloc_do_not_use<";
	serializeType(getShugarizedType().getDisplayType(), OS, ctx);
	OS << ">(";
	serializeExpression(getSize(), OS, ctx);
	OS << ")";
}
void mlir::rlc::ReturnStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);

	OS << "return";
	auto terminator = mlir::cast<mlir::rlc::Yield>(getBody().front().back());
	if (terminator.getArguments().size() == 0)
	{
		serializeCommentOrNewLine(getOperation(), OS);
		return;
	}
	OS << " ";
	assert(terminator.getArguments().size() == 1);
	auto toReturn = terminator.getArguments().front();

	// if there is a construct it means that we have generated a copy out
	// out of a return statement. in that case there is a assigment operation
	// as other use the return value
	if (auto construct =
					mlir::dyn_cast<mlir::rlc::ConstructOp>(toReturn.getDefiningOp()))
	{
		auto iter = llvm::find_if(
				construct.getResult().getUsers(), [](mlir::Operation* op) {
					return mlir::isa<mlir::rlc::ImplicitAssignOp>(op);
				});
		auto original =
				mlir::cast<mlir::rlc::ImplicitAssignOp>(iter.getCurrent().getUser())
						.getRhs();
		serializeExpression(original, OS, ctx);
	}
	else
		serializeExpression(toReturn, OS, ctx);

	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::EqualOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " == ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::NotEqualOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " != ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::GreaterEqualOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " >= ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::GreaterOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " > ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::MinusOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "-";
	serializeExpression(getLhs(), OS, ctx);
}

void mlir::rlc::LessEqualOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " <= ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::LessOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " < ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::EnumUse::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeType(getResult().getType(), OS, ctx);
	OS << "::" << getUserWrittenEnum();
}

void mlir::rlc::ReminderOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " % ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::DivOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " / ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::MultOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " * ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::AddOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " + ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::ContinueStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);

	OS << "continue";

	serializeCommentOrNewLine(getOperation(), OS);
}
void mlir::rlc::BreakStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);

	OS << "break";

	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::ForLoopVarDeclOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
}

void mlir::rlc::ForFieldStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << "for ";
	for (auto name : llvm::drop_end(getNames()))
	{
		OS << mlir::cast<mlir::StringAttr>(name).getValue() << ", ";
	}
	OS << mlir::cast<mlir::StringAttr>(getNames()[getNames().size() - 1])
						.getValue()
		 << " of ";

	auto terminator = mlir::cast<mlir::rlc::Yield>(getCondition().front().back());

	for (auto exp : llvm::drop_end(terminator.getArguments()))
	{
		serializeExpression(exp, OS, ctx);
		OS << ", ";
	}
	serializeExpression(terminator.getArguments().back(), OS, ctx);

	OS << ":";
	serializeCommentOrNewLine(getOperation(), OS);

	{
		auto _ = ctx.increaseIndent();
		serializeBlock(getBody().front(), OS, ctx, true);
	}
}

void mlir::rlc::ForLoopStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << "for ";
	auto var = *getBody().getOps<mlir::rlc::ForLoopVarDeclOp>().begin();
	OS << var.getName() << " in ";

	auto terminator =
			mlir::cast<mlir::rlc::Yield>(getRangeExpression().front().back());
	serializeExpression(terminator.getArguments()[0], OS, ctx);
	OS << ":";

	serializeCommentOrNewLine(getOperation(), OS);
	{
		auto _ = ctx.increaseIndent();
		serializeBlock(getBody().front(), OS, ctx, true);
	}
}

void mlir::rlc::WhileStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << "while ";
	auto terminator = mlir::cast<mlir::rlc::Yield>(getCondition().front().back());
	serializeExpression(terminator.getArguments()[0], OS, ctx);
	OS << ":";

	serializeCommentOrNewLine(getOperation(), OS);
	{
		auto _ = ctx.increaseIndent();
		serializeBlock(getBody().front(), OS, ctx, true);
	}
}

// the text is kept without its margin; the closing """ goes one level deeper
// than the statement that holds the string
static void serializeFormatString(
		mlir::rlc::FormatStringOp op,
		llvm::raw_ostream& OS,
		mlir::rlc::SerializationContext& ctx);

void mlir::rlc::FormatStringOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	auto guard = ctx.increaseIndent();
	serializeFormatString(*this, OS, ctx);
}

// writes the format string with its text at the current indentation
static void serializeFormatString(
		mlir::rlc::FormatStringOp op,
		llvm::raw_ostream& OS,
		mlir::rlc::SerializationContext& ctx)
{
	auto getLeader = [&]() { return op.getLeader(); };
	auto getRaw = [&]() { return op.getRaw(); };
	OS << "\"\"\"";
	if (getLeader() != "@")
		OS << getLeader();
	OS << "\n";
	llvm::StringRef raw = getRaw();
	while (not raw.empty())
	{
		auto [line, rest] = raw.split('\n');
		if (not line.empty())
			ctx.indent(OS);
		OS << line << "\n";
		raw = rest;
	}
	ctx.indent(OS);
	OS << "\"\"\"";
}

void mlir::rlc::InitializerListOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "[";
	auto yield = mlir::cast<mlir::rlc::Yield>(getBody().front().getTerminator());
	size_t i = 0;
	for (auto entry : yield.getArguments())
	{
		serializeExpression(entry, OS, ctx);
		if (++i != yield.getArguments().size())
			OS << ", ";
	}
	OS << "]";
}

void mlir::rlc::IfStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	// if we are the first operation in the else block of our parent if
	// instruction we can emit the `else if` syntax
	if (auto castedParent =
					mlir::dyn_cast<mlir::rlc::IfStatement>(getOperation()->getParentOp());
			not castedParent or
			firstWritten(castedParent.getElseBranch().front()) != getOperation())
		ctx.indent(OS);
	OS << "if ";
	auto terminator = mlir::cast<mlir::rlc::Yield>(getCondition().front().back());
	serializeExpression(terminator.getArguments()[0], OS, ctx);
	OS << ":";

	serializeCommentOrNewLine(getOperation(), OS);
	{
		auto _ = ctx.increaseIndent();
		serializeBlock(getTrueBranch().front(), OS, ctx, true);
	}
	if (getElseBranch().front().getOperations().size() == 1 and
			mlir::isa<mlir::rlc::Yield>(getElseBranch().front().getTerminator()))
		return;
	ctx.indent(OS);
	{
		if (mlir::isa<mlir::rlc::IfStatement>(firstWritten(getElseBranch().front())))
		{
			OS << "else ";
			serializeBlock(getElseBranch().front(), OS, ctx, true);
		}
		else
		{
			OS << "else:";
			if (auto comment = getOperation()->getAttrOfType<mlir::StringAttr>(
							"else_comment"))
				OS << " #" << comment.getValue();
			else
				OS << "\n";

			auto _ = ctx.increaseIndent();
			serializeBlock(getElseBranch().front(), OS, ctx, true);
		}
	}
}

void mlir::rlc::IsOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getExpression(), OS, ctx);
	OS << " is ";
	if (getShugarizedType().has_value())
	{
		serializeType(getShugarizedType()->getDisplayType(), OS, ctx);
	}
	else
		serializeType(getTypeOrTrait(), OS, ctx);
}

void mlir::rlc::NotOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "!";
	serializeExpression(getLhs(), OS, ctx);
}

void mlir::rlc::OrOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " or ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::AndOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getLhs(), OS, ctx);
	OS << " and ";
	serializeExpression(getRhs(), OS, ctx);
}

void mlir::rlc::CanOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "can ";
	serializeExpression(getCallee(), OS, ctx);
}

void mlir::rlc::TypeAliasOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << "using " << getName() << " = ";
	serializeType(getShugarizedType().value().getDisplayType(), OS, ctx);

	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::ConstantGlobalOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << "const " << getName() << " = ";
	if (auto casted = mlir::dyn_cast<mlir::IntegerAttr>(getValues()))
	{
		OS << casted.getInt();
	}
	else if (auto casted = mlir::dyn_cast<mlir::FloatAttr>(getValues()))
	{
		OS << casted.getValue();
	}
	else if (auto casted = mlir::dyn_cast<mlir::FlatSymbolRefAttr>(getValues()))
	{
		OS << casted.getValue() << "()";
	}
	else
	{
		getValues().dump();
		abort();
	}

	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::StatementList::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	auto _ = ctx.increaseIndent();
	serializeBlock(getBody().front(), OS, ctx, true);
}

void mlir::rlc::FunctionOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	if (getOperation()->hasAttr(neverInlineAttrName))
	{
		OS << "@never_inline\n";
		ctx.indent(OS);
	}
	bool isGenerator = getOperation()->hasAttr("generator");
	if (isDeclaration())
		OS << "ext ";
	OS << (isGenerator ? "gen" : "fun");
	llvm::SmallVector<mlir::Type, 2> tArgs;
	for (auto tArg : getTemplateParameters())
	{
		tArgs.push_back(mlir::cast<mlir::TypeAttr>(tArg).getValue());
	}
	if (getIsMemberFunction())
	{
		auto classType =
				mlir::cast<mlir::rlc::ClassType>(getFunctionType().getInput(0));
		for (auto tArg : classType.getExplicitTemplateParameters())
			tArgs.erase(tArgs.begin());
	}
	if (not tArgs.empty())
	{
		OS << "<";
		for (auto arg : llvm::drop_end(tArgs))
		{
			serializeTypeDecl(
					arg, OS, ctx, "", getOperation(), getTemplateParameters());
			OS << ", ";
		}
		serializeTypeDecl(
				tArgs.back(), OS, ctx, "", getOperation(), getTemplateParameters());
		OS << ">";
	}
	OS << " " << getUnmangledName() << "(";
	size_t current = 0;
	for (const auto& [argument, type] :
			 llvm::zip(getInfo().getArguments(), getType().getInputs()))
	{
		auto iteration = current++;
		if (iteration == 0 and getIsMemberFunction())
			continue;

		serializeType(writtenType(argument.getShugarizedType(), type), OS, ctx);
		OS << " " << argument.getName();
		if (iteration + 1 != getArgNames().size())
		{
			OS << ", ";
		}
	}
	OS << ")";
	if (returnsVoid(getType()).failed() and not isGenerator)
	{
		OS << " -> ";

		serializeType(
				writtenType(
						getInfo().getShugarizedReturnType(), getType().getResult(0)),
				OS,
				ctx);
	}
	serializeRequirements(getPrecondition(), OS, ctx);
	if (isDeclaration())
	{
		serializeCommentOrNewLine(getOperation(), OS);
		return;
	}
	OS << ":";
	serializeCommentOrNewLine(getOperation(), OS);

	auto _ = ctx.increaseIndent();
	if (isGenerator)
	{
		// the body is the format string the function returns
		mlir::rlc::FormatStringOp formatString = nullptr;
		getBody().walk([&](mlir::rlc::FormatStringOp op) {
			if (formatString == nullptr)
				formatString = op;
		});
		assert(formatString != nullptr);
		ctx.indent(OS);
		serializeFormatString(formatString, OS, ctx);
		OS << "\n";
		return;
	}
	serializeBlock(getBody().front(), OS, ctx, true);
}

void mlir::rlc::Import::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << "import " << getText() << "";

	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::ExpressionStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	auto terminator = mlir::cast<mlir::rlc::Yield>(getBody().front().back());
	auto* toWrite = terminator->getPrevNode();

	serializeExpression(toWrite, OS, ctx);
	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::StorageCast::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getOperand(), OS, ctx);
}

void mlir::rlc::ActionStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << "act " << getName() << "(";
	size_t current = 0;
	for (const auto& [argument, type] :
			 llvm::zip(getInfo().getArguments(), getResultTypes()))
	{
		// skip context types obtained from the action function signature
		auto iteration = current++;
		if (mlir::isa<mlir::rlc::ContextType>(type))
		{
			continue;
		}

		serializeType(writtenType(argument.getShugarizedType(), type), OS, ctx);
		OS << " " << argument.getName();
		if (iteration + 1 != getResultTypes().size())
		{
			OS << ", ";
		}
	}
	OS << ")";
	serializeRequirements(getPrecondition(), OS, ctx);

	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::ActionsStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << "actions:";
	serializeCommentOrNewLine(getOperation(), OS);
	auto _ = ctx.increaseIndent();
	for (size_t i = 0; i != getActions().size(); i++)
	{
		auto& block = getActions()[i];
		serializeBlock(block.front(), OS, ctx, true);
		if (getActions().size() == i + 1)
			continue;
		auto& nextBlock = getActions()[i + 1];
		mlir::Operation* last = nullptr;
		for (auto& op : block.front())
			if (isWritten(op))
				last = &op;
		if (last == nullptr or
				not areConsecutive(
						getEndLocation(last),
						nextBlock.front().front().getLoc()))
			OS << "\n";
	}
}

void mlir::rlc::ShortCircuitingAnd::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(
			mlir::cast<mlir::rlc::Yield>(getLhs().front().getTerminator())
					.getArguments()[0],
			OS,
			ctx);
	OS << " and ";
	serializeExpression(
			mlir::cast<mlir::rlc::Yield>(getRhs().front().getTerminator())
					.getArguments()[0],
			OS,
			ctx);
}

void mlir::rlc::ConditionOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(getValidator(), OS, ctx);
}

void mlir::rlc::UsingTypeOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << "using " << getName() << " = type(";
	serializeExpression(
			mlir::cast<mlir::rlc::Yield>(getBody().front().getTerminator())
					.getArguments()[0],
			OS,
			ctx);
	OS << ")";

	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::ShortCircuitingOr::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeExpression(
			mlir::cast<mlir::rlc::Yield>(getLhs().front().getTerminator())
					.getArguments()[0],
			OS,
			ctx);
	OS << " or ";
	serializeExpression(
			mlir::cast<mlir::rlc::Yield>(getRhs().front().getTerminator())
					.getArguments()[0],
			OS,
			ctx);
}

static void serializeSubAction(
		mlir::Operation* op,
		bool runOnce,
		bool declaresVar,
		mlir::Region& forwardedArgs,
		mlir::Region& frames,
		llvm::raw_ostream& OS,
		mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);

	OS << "subaction";
	if (not runOnce)
		OS << "*";

	auto yield =
			mlir::cast<mlir::rlc::Yield>(forwardedArgs.front().getTerminator());

	if (not yield.getArguments().empty())
	{
		OS << "(";
		for (auto arg : llvm::drop_end(yield.getArguments()))
		{
			serializeExpression(arg, OS, ctx);
			OS << ", ";
		}
		serializeExpression(yield.getArguments().back(), OS, ctx);
		OS << ")";
	}

	yield = mlir::cast<mlir::rlc::Yield>(frames.front().getTerminator());
	if (declaresVar)
	{
		auto stmt = mlir::dyn_cast<mlir::rlc::DeclarationStatement>(
				yield.getArguments()[0].getDefiningOp());
		OS << " ";
		OS << stmt.getSymName();
		OS << " = ";
		serializeExpression(
				mlir::cast<mlir::rlc::Yield>(stmt.getBody().front().getTerminator())
						.getArguments()[0],
				OS,
				ctx);

		serializeCommentOrNewLine(op, OS);
		return;
	}
	OS << " ";

	for (auto arg : llvm::drop_end(yield.getArguments()))
	{
		serializeExpression(arg, OS, ctx);
		OS << ", ";
	}
	serializeExpression(yield.getArguments().back(), OS, ctx);

	serializeCommentOrNewLine(op, OS);
}

void mlir::rlc::SubActionInfo::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeSubAction(
			getOperation(),
			getRunOnce(),
			getDeclaresVar(),
			getForwardedArgs(),
			getArguments(),
			OS,
			ctx);
}

// a template action function keeps those that depend on its parameters
void mlir::rlc::SubActionStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	serializeSubAction(
			getOperation(),
			getRunOnce(),
			not getName().empty(),
			getForwardedArgs(),
			getBody(),
			OS,
			ctx);
}

void mlir::rlc::ActionTemplate::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	getFunction().serialize(OS, ctx);
}

void mlir::rlc::ActionInstance::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	if (getOperation()->hasAttr("emit_classes"))
		OS << "@classes\n";
	OS << "act " << getName() << " -> " << getFrameName() << " = "
		 << getTemplateName();
	serializeTemplateArguments(getShugarizedTypes(), OS, ctx);
	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::ActionFunction::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	if (getOperation()->hasAttr("emit_classes"))
		OS << "@classes\n";
	OS << "act";
	if (auto holder = getOperation()->getParentOfType<ActionTemplate>())
	{
		OS << "<";
		llvm::interleaveComma(
				holder.getTemplateParameters().getAsValueRange<mlir::TypeAttr>(),
				OS,
				[&](mlir::Type type) {
					serializeTypeDecl(
							type, OS, ctx, "", holder, holder.getTemplateParameters());
				});
		OS << ">";
	}
	OS << " " << getUnmangledName() << "(";
	size_t current = 0;
	for (const auto& [argument, type] :
			 llvm::zip(getInfo().getArguments(), getType().getInputs()))
	{
		auto iteration = current++;

		serializeType(writtenType(argument.getShugarizedType(), type), OS, ctx);
		OS << " " << argument.getName();
		if (iteration + 1 != getArgNames().size())
		{
			OS << ", ";
		}
	}
	OS << ")";
	OS << " -> ";

	OS << getClassType().getName();
	serializeRequirements(getPrecondition(), OS, ctx);
	OS << ":";

	serializeCommentOrNewLine(getOperation(), OS);

	auto _ = ctx.increaseIndent();
	serializeBlock(getBody().front(), OS, ctx, true);
}

void mlir::rlc::FlatFunctionOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	assert(false && "not implemented");
}

llvm::StringRef mlir::rlc::AddOp::getInfixSyntax() { return " + "; }

llvm::StringRef mlir::rlc::InitOp::getInfixSyntax() { return ""; }

llvm::StringRef mlir::rlc::SubOp::getInfixSyntax() { return " - "; }

llvm::StringRef mlir::rlc::NotEqualOp::getInfixSyntax() { return " != "; }

llvm::StringRef mlir::rlc::AndOp::getInfixSyntax() { return " and "; }

llvm::StringRef mlir::rlc::OrOp::getInfixSyntax() { return " or "; }

llvm::StringRef mlir::rlc::LessEqualOp::getInfixSyntax() { return " <= "; }

llvm::StringRef mlir::rlc::GreaterEqualOp::getInfixSyntax() { return " >= "; }

llvm::StringRef mlir::rlc::LessOp::getInfixSyntax() { return " < "; }

llvm::StringRef mlir::rlc::GreaterOp::getInfixSyntax() { return " > "; }

llvm::StringRef mlir::rlc::DivOp::getInfixSyntax() { return " / "; }

llvm::StringRef mlir::rlc::NotOp::getInfixSyntax() { return "!"; }

llvm::StringRef mlir::rlc::MinusOp::getInfixSyntax() { return "-"; }

llvm::StringRef mlir::rlc::MultOp::getInfixSyntax() { return " * "; }
llvm::StringRef mlir::rlc::ReminderOp::getInfixSyntax() { return " % "; }

llvm::StringRef mlir::rlc::EqualOp::getInfixSyntax() { return " == "; }

void mlir::rlc::ReturnTypeStatement::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << "return ";
	serializeType(getShugarizedType().getDisplayType(), OS, ctx);
	serializeCommentOrNewLine(getOperation(), OS);
}

static void serializeCompileTimeKind(mlir::Type kind, llvm::raw_ostream& OS)
{
	if (mlir::isa<mlir::rlc::TypeType>(kind))
		OS << "type";
	else
		OS << mlir::rlc::prettyType(kind);
}

void mlir::rlc::CompileTimeFunctionOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	bool isGenerator = getOperation()->hasAttr("generator");
	bool isMap = getOperation()->hasAttr("map_row");
	if (isMap)
	{
		if (getOperation()->hasAttr("pattern_parameters"))
			OS << "for";
	}
	else
		OS << (isGenerator ? "gen" : "fun");
	if (auto parameters =
					getOperation()->getAttrOfType<mlir::ArrayAttr>("pattern_parameters"))
	{
		OS << "<";
		llvm::interleaveComma(
				parameters.getAsValueRange<mlir::TypeAttr>(), OS, [&](mlir::Type type) {
					serializeTypeDecl(type, OS, ctx, "", getOperation(), parameters);
				});
		OS << ">";
	}
	if (isMap)
	{
		if (getOperation()->hasAttr("pattern_parameters"))
			OS << " ";
		auto* row = getOperation();
		while (true)
		{
			auto input = row->getAttrOfType<mlir::TypeAttr>("map_input");
			serializeType(input.getValue(), OS, ctx);
			row = row->getNextNode();
			if (!row || !row->hasAttr("map_extra"))
				break;
			OS << ", ";
		}
		OS << " -> ";
		auto result = mlir::cast<ReturnTypeStatement>(firstWritten(getBody().front()));
		serializeType(result.getShugarizedType().getDisplayType(), OS, ctx);
		serializeCommentOrNewLine(getOperation(), OS);
		return;
	}
	OS << " " << getUnmangledName() << "(";
	auto patterns =
			getOperation()->getAttrOfType<mlir::ArrayAttr>("type_patterns");
	for (const auto& [index, name, kind] :
			 llvm::enumerate(getArgNames(), getFunctionType().getInputs()))
	{
		if (index != 0)
			OS << ", ";
		serializeCompileTimeKind(kind, OS);
		if (patterns)
		{
			auto pattern = mlir::cast<mlir::TypeAttr>(patterns[index]).getValue();
			if (!mlir::isa<mlir::rlc::TypeType>(pattern))
			{
				OS << "<";
				serializeType(pattern, OS, ctx);
				OS << ">";
			}
		}
		OS << " " << name;
	}
	OS << ")";
	auto result = getFunctionType().getResult(0);
	if (not mlir::isa<mlir::rlc::VoidType>(result) and not isGenerator)
	{
		OS << " -> ";
		serializeCompileTimeKind(result, OS);
	}
	OS << ":";
	serializeCommentOrNewLine(getOperation(), OS);

	auto _ = ctx.increaseIndent();
	if (isGenerator)
	{
		// the body is the format string the function returns
		mlir::rlc::FormatStringOp formatString = nullptr;
		getBody().walk([&](mlir::rlc::FormatStringOp op) {
			if (formatString == nullptr)
				formatString = op;
		});
		assert(formatString != nullptr);
		ctx.indent(OS);
		serializeFormatString(formatString, OS, ctx);
		OS << "\n";
		return;
	}
	serializeBlock(getBody().front(), OS, ctx, true);
}

void mlir::rlc::StaticPrintOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	ctx.indent(OS);
	OS << "static_print(";
	if (getShugarizedType().has_value())
	{
		OS << "type ";
		serializeType(getShugarizedType()->getDisplayType(), OS, ctx);
	}
	else
	{
		serializeExpression(
				mlir::cast<mlir::rlc::Yield>(getBody().front().getTerminator())
						.getArguments()[0],
				OS,
				ctx);
	}
	OS << ")";
	serializeCommentOrNewLine(getOperation(), OS);
}

void mlir::rlc::TypeExpressionOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	if (getWrittenWithKeyword())
		OS << "type ";
	serializeType(getShugarizedType().getDisplayType(), OS, ctx);
}

void mlir::rlc::CompileTimeCallOp::serialize(
		llvm::raw_ostream& OS, mlir::rlc::SerializationContext& ctx)
{
	OS << getCalleeName() << "(";
	for (auto [index, argument] : llvm::enumerate(getArgs()))
	{
		if (index != 0)
			OS << ", ";
		serializeExpression(argument, OS, ctx);
	}
	OS << ")";
}
