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
#include "rlc/parser/Parser.hpp"

#include <system_error>

#include "llvm/ADT/ScopeExit.h"
#include "llvm/Support/Error.h"
#include "rlc/dialect/TypeRequirements.hpp"
#include "rlc/parser/Lexer.hpp"
#include "rlc/utils/Error.hpp"

using namespace llvm;
using namespace rlc;
using namespace std;

[[nodiscard]] mlir::Location Parser::getCurrentSourcePos() const { return pos; }

[[nodiscard]] mlir::Location Parser::getLastTokenEndPos() const
{
	return lastTokenEndpos;
}

mlir::Location Parser::sourceLocation(size_t line, size_t column) const
{
	if (line == 1)
		column += columnOffset;
	return mlir::FileLineColLoc::get(
			ctx, fileName, line + lineOffset, std::max<int64_t>(1, column));
}

void Parser::next()
{
	lastTokenEndpos = sourceLocation(
			lexer.getCurrentLine(), lexer.getLastNonWhiteSpaceColumn());
	if (current == Token::Identifier)
		lIdent = lexer.lastIndent();
	if (current == Token::Int64 or current == Token::Character)
	{
		lInt64 = lexer.lastInt64();
		lString = lexer.lastString();
	}
	if (current == Token::Double)
	{
		lDouble = lexer.lastDouble();
		lString = lexer.lastString();
	}
	if (current == Token::KeywordComment)
	{
		lString = lexer.lastString();
	}
	if (current == Token::String)
		lString = lexer.lastString();
	if (current == Token::FormatString)
		lFormatString = lexer.lastFormatString();
	current = lexer.next();
	pos = sourceLocation(lexer.getStartOfTokenLine(), lexer.getStartOfTokenCol());
}

bool Parser::accept(Token t)
{
	if (current != t)
		return false;

	next();
	return true;
}

bool Parser::acceptOpenAngle()
{
	if (current != Token::LAng)
		return false;
	// tell the lexer before it reads past the <, so that a newline right after
	// it is already skipped
	lexer.openAngle();
	next();
	return true;
}

llvm::Expected<Token> Parser::expectOpenAngle()
{
	if (acceptOpenAngle())
		return Token::LAng;
	return expect(Token::LAng);
}

bool Parser::acceptCloseAngle()
{
	if (current != Token::RAng)
		return false;
	lexer.closeAngle();
	next();
	return true;
}

llvm::Expected<Token> Parser::expectCloseAngle()
{
	if (acceptCloseAngle())
		return Token::RAng;
	return expect(Token::RAng);
}

bool Parser::acceptEndOfLine()
{
	if (current == Token::KeywordComment)
	{
		auto c = comment();
		if (!c)
		{
			abort();
		}
		return true;
	}

	return accept(Token::Newline);
}

Expected<Token> Parser::expect(Token t)
{
	if (accept(t))
		return t;

	std::string errorMessage = "Unexpected token: \'";
	errorMessage += tokenToString(current);
	errorMessage += "\', expected \'";
	errorMessage += tokenToString(t);
	errorMessage += "\'";
	return make_error<RlcError>(
			std::move(errorMessage),
			RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
			getCurrentSourcePos());
}

#define EXPECT(Token, ...)                                                     \
	if (auto e = expect(Token); !e)                                              \
	{                                                                            \
		__VA_ARGS__;                                                               \
		return e.takeError();                                                      \
	}

#define EXPECT_OPEN_ANGLE(...)                                                 \
	if (auto e = expectOpenAngle(); !e)                                          \
	{                                                                            \
		__VA_ARGS__;                                                               \
		return e.takeError();                                                      \
	}

#define EXPECT_CLOSE_ANGLE(...)                                                \
	if (auto e = expectCloseAngle(); !e)                                         \
	{                                                                            \
		__VA_ARGS__;                                                               \
		return e.takeError();                                                      \
	}

#define TRY(outVar, expression, ...)                                           \
	auto outVar = expression;                                                    \
	if (!outVar)                                                                 \
	{                                                                            \
		__VA_ARGS__;                                                               \
		return outVar.takeError();                                                 \
	}

Expected<mlir::rlc::Comment> Parser::endOfLine()
{
	if (current == Token::KeywordComment)
	{
		return comment();
	}

	EXPECT(Token::Newline);
	return mlir::rlc::Comment(nullptr);
}

llvm::Expected<mlir::Value> Parser::builtinFromArray()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordFromArray);
	EXPECT_OPEN_ANGLE();
	TRY(shugarType, singleTypeUse());
	EXPECT_CLOSE_ANGLE();
	EXPECT(Token::LPar);
	TRY(size, expression());
	EXPECT(Token::RPar);

	return builder.createFromByteArrayOp(
			location, shugarType->getType(), *size, *shugarType);
}

llvm::Expected<mlir::Value> Parser::stringExpression()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::String);
	auto value = builder.create<mlir::rlc::StringLiteralOp>(location, lString);
	if (not accept<Token::Identifier>())
		return value;

	location = getCurrentSourcePos();
	auto ref = builder.createUnresolvedReference(location, lIdent);

	location = getCurrentSourcePos();
	auto op =
			builder
					.create<mlir::rlc::CallOp>(
							location, unkType(), ref, false, mlir::ValueRange({ value }))
					.getResult(0);
	op.getDefiningOp()->setAttr("post_fix_call", builder.getUnitAttr());
	return op;
}

// initializerList: "[" (expression ( "," expression)*)? "]"
llvm::Expected<mlir::Value> Parser::initializerList()
{
	auto location = getCurrentSourcePos();
	auto insertionPoint = builder.saveInsertionPoint();
	EXPECT(Token::LSquare);
	mlir::Region region;
	auto* bb = builder.createBlock(&region);
	builder.setInsertionPointToStart(bb);

	llvm::SmallVector<mlir::Value> expressions;

	auto onExit = [&]() -> mlir::Value {
		builder.create<mlir::rlc::Yield>(location, expressions);
		builder.restoreInsertionPoint(insertionPoint);
		auto toReturn = builder.create<mlir::rlc::InitializerListOp>(
				location, mlir::rlc::UnknownType::get(builder.getContext()));
		toReturn.getBody().takeBody(region);
		return toReturn;
	};

	if (accept<Token::RSquare>())
		return onExit();

	do
	{
		while (acceptEndOfLine() or accept<Token::Indent>() or
					 accept<Token::Deindent>())
			;
		TRY(arg, expression(), onExit());
		expressions.push_back(*arg);
	} while (accept<Token::Comma>());
	EXPECT(Token::RSquare, onExit());

	return onExit();
}

llvm::Expected<mlir::Value> Parser::builtinToArray()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordToArray);
	EXPECT(Token::LPar);
	TRY(size, expression());
	EXPECT(Token::RPar);

	return builder.create<mlir::rlc::AsByteArrayOp>(
			location, mlir::rlc::UnknownType::get(builder.getContext()), *size);
}

// builtinMangedName : "__builtin_mangled_name(" expression ")"
Expected<mlir::Value> Parser::builtinMangledName()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordMangledName);
	EXPECT(Token::LPar);
	TRY(arg, expression());
	EXPECT(Token::RPar);

	return builder.create<mlir::rlc::BuiltinMangledNameOp>(location, *arg);
}

// builtinMangedName : "__builtin_as_ptr_do_no_use(" expression ")"
Expected<mlir::Value> Parser::builtinAsPtr()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordAsPtr);
	EXPECT(Token::LPar);
	TRY(arg, expression());
	EXPECT(Token::RPar);

	return builder.create<mlir::rlc::BuiltinAsPtr>(location, *arg);
}

// builtinMalloc : "__builtin_destroy_do_not_use(" expression ")"
Expected<mlir::Operation*> Parser::builtinDestroy()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordDestroy);
	EXPECT(Token::LPar);
	TRY(arg, expression());
	EXPECT(Token::RPar);

	return builder.create<mlir::rlc::DestroyOp>(location, *arg);
}

// builtinMalloc : "__builtin_construct_do_not_use(" expression ")"
Expected<mlir::Operation*> Parser::builtinConstruct()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordContstruct);
	EXPECT(Token::LPar);
	TRY(arg, expression());
	EXPECT(Token::RPar);

	return builder.create<mlir::rlc::InplaceInitializeOp>(location, *arg);
}

// builtinMalloc : "__builtin_malloc_do_not_use<" typeUse ">(" expression ")"
Expected<mlir::Value> Parser::builtinMalloc()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordMalloc);
	EXPECT_OPEN_ANGLE();
	TRY(shugarType, singleTypeUse());
	EXPECT_CLOSE_ANGLE();
	EXPECT(Token::LPar);
	TRY(size, expression());
	EXPECT(Token::RPar);

	return builder.create<mlir::rlc::MallocOp>(
			location,
			mlir::rlc::OwningPtrType::get(shugarType->getType()),
			*size,
			*shugarType);
}

// builtinFree : "__builtin_free_do_not_use(" expression ")\n"
Expected<mlir::rlc::FreeOp> Parser::builtinFree()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordFree);
	EXPECT(Token::LPar);
	TRY(toDelete, expression());
	EXPECT(Token::RPar);

	return builder.create<mlir::rlc::FreeOp>(location, *toDelete);
}

/**
 * primaryExpression : Ident ("::" Ident)? | Double | int64 | "true" | "false" |
 * "(" expression ")"  | builtinMalloc | builtinFromArray | builtinToArray |
 * initializerList | string
 */
Expected<mlir::Value> Parser::primaryExpression()
{
	auto location = getCurrentSourcePos();

	if (accept<Token::Identifier>())
	{
		auto enumName = lIdent;
		if (not accept<Token::ColonsColons>())
		{
			auto templateArguments = tryCallTemplateArguments();
			return builder.create<mlir::rlc::UnresolvedReference>(
					location, unkType(), enumName, templateArguments);
		}

		std::string enumField = "";
		if (accept(Token::Identifier))
		{
			enumField = lIdent;
		}

		auto toReturn = builder.create<mlir::rlc::UncheckedEnumUse>(
				location,
				mlir::rlc::UnknownType::get(builder.getContext()),
				enumName,
				enumField);
		if (enumField.empty())
			EXPECT(Token::Identifier);
		return toReturn;
	}

	if (accept<Token::Double>())
		return builder.create<mlir::rlc::Constant>(location, lDouble, lString);

	if (accept<Token::Int64>())
		return builder.create<mlir::rlc::Constant>(location, lInt64, lString);

	if (accept<Token::Character>())
		return builder.create<mlir::rlc::Constant>(
				location, int8_t(lInt64), lString);

	if (accept<Token::KeywordFalse>())
		return builder.create<mlir::rlc::Constant>(location, false);

	if (accept<Token::KeywordTrue>())
		return builder.create<mlir::rlc::Constant>(location, true);

	if (current == Token::KeywordMalloc)
		return builtinMalloc();

	if (current == Token::KeywordFromArray)
		return builtinFromArray();

	if (current == Token::KeywordMangledName)
		return builtinMangledName();

	if (current == Token::KeywordAsPtr)
		return builtinAsPtr();

	if (current == Token::String)
		return stringExpression();

	if (current == Token::FormatString)
		return formatStringExpression();

	if (current == Token::KeywordToArray)
		return builtinToArray();

	auto pos = getCurrentSourcePos();
	if (accept<Token::LPar>())
	{
		TRY(exp, expression());
		EXPECT(Token::RPar);
		return builder.createBracketsOp(pos, (*exp).getType(), *exp);
	}

	if (current == Token::LSquare)
	{
		return initializerList();
	}

	return make_error<RlcError>(
			" empty expression",
			RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
			location);
}

/**
 * argumentExpressionList : (expression",")*expression
 */
Expected<SmallVector<mlir::Value, 3>> Parser::argumentExpressionList()
{
	SmallVector<mlir::Value, 3> exps;
	if (current == Token::RPar)
		return exps;

	do
	{
		// a type passed to a compile time function, as in f(type Vector<Int>)
		auto location = getCurrentSourcePos();
		if (accept<Token::KeywordType>())
		{
			TRY(type, singleTypeUse());
			exps.emplace_back(builder.create<mlir::rlc::TypeExpressionOp>(
					location, unkType(), *type, true));
			continue;
		}
		TRY(exp, expression());
		exps.emplace_back(std::move(*exp));
	} while (accept<Token::Comma>());

	return exps;
}

mlir::Type Parser::unkType() { return mlir::rlc::UnknownType::get(ctx); }

/**
 * usingTypeStatement : `using` ident `=` `Type` `(` expression `)`
 */
Expected<mlir::Operation*> Parser::usingTypeStatement()
{
	EXPECT(Token::KeywordUsing);
	auto location = getCurrentSourcePos();
	auto startLocation = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
	EXPECT(Token::Identifier);
	auto endLocation = mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos());
	auto typeName = lIdent;
	EXPECT(Token::Equal);
	if (not accept<Token::KeywordType>())
	{
		TRY(shugarType, singleTypeUse());
		return builder.create<mlir::rlc::TypeAliasOp>(
				location,
				typeName,
				shugarType->getType(),
				mlir::rlc::SourceRangeAttr::get(startLocation, endLocation),
				*shugarType);
	}
	EXPECT(Token::LPar);

	auto usingOp = builder.create<mlir::rlc::UsingTypeOp>(location, lIdent);
	auto* bb = builder.createBlock(&usingOp.getBody());
	builder.setInsertionPointToStart(bb);

	auto onExit = [&](mlir::Value val) {
		if (not val)
			val = builder.create<mlir::rlc::Constant>(getCurrentSourcePos(), false);
		builder.create<mlir::rlc::Yield>(location, mlir::ValueRange({ val }));
		builder.setInsertionPointAfter(usingOp);
	};

	TRY(accExp, expression(), onExit(nullptr));
	EXPECT(Token::RPar);

	onExit(*accExp);

	return usingOp;
}

// canExpression : "can"? postFixExpression
llvm::Expected<mlir::Value> Parser::canCallExpression()
{
	auto location = getCurrentSourcePos();
	if (not accept<Token::KeywordCan>())
		return postFixExpression();

	auto canExp = builder.create<mlir::rlc::UncheckedCanOp>(location);
	auto* bb = builder.createBlock(&canExp.getBody());
	builder.setInsertionPointToStart(bb);

	// what was read stays, for the suggestions of the language server
	auto onExit = [&]() {
		for (auto& op : llvm::make_early_inc_range(*bb))
			op.moveBefore(canExp);
		builder.setInsertionPointAfter(canExp);
		canExp.erase();
	};

	TRY(exp, postFixExpression(), onExit());
	builder.setInsertionPointAfter(canExp);
	return canExp;
}

/**
 * postFixExpression :
 *			((postFixExpression)*
 *					"is" type
 *					| "is" "Alternative"
 *					|("["expression"]"
 *					|"("argumentExpressionList ")" |
 *					. identifier? [callTemplateArguments? "(" argumentExpressionList")"]))
 *			| primaryExpression
 */
Expected<mlir::Value> Parser::postFixExpression()
{
	TRY(maybeExp, primaryExpression());
	auto exp = std::move(*maybeExp);

	while (true)
	{
		auto location = getCurrentSourcePos();
		if (accept<Token::KeywordIs>())
		{
			if (accept<Token::KeywordAlternative>())
			{
				exp = builder.create<mlir::rlc::IsAlternativeTypeOp>(location, exp)
									.getResult();
				continue;
			}

			TRY(shugarType, singleTypeUse());
			exp = builder
								.create<mlir::rlc::UncheckedIsOp>(
										location, exp, shugarType->getType(), *shugarType)
								.getResult();
			continue;
		}
		if (accept<Token::LPar>())
		{
			TRY(args, argumentExpressionList());
			EXPECT(Token::RPar);
			exp =
					builder
							.create<mlir::rlc::CallOp>(location, unkType(), exp, false, *args)
							.getResult(0);
			continue;
		}

		if (accept<Token::LSquare>())
		{
			TRY(accExp, expression());
			EXPECT(Token::RSquare);
			exp = builder.create<mlir::rlc::ArrayAccess>(
					location, unkType(), exp, *accExp);
			continue;
		}

		if (accept<Token::Dot>())
		{
			// if the member name is missing emit the access anyway and so that the
			// lsp still knows there is a member access and can autocomplete. 			if
			std::string memberName = "";
			if (accept<Token::Identifier>())
				memberName = lIdent;
			auto templateArguments = tryCallTemplateArguments();
			auto callLoc = getCurrentSourcePos();
			if (not accept<Token::LPar>())
			{
				exp = builder.create<mlir::rlc::UnresolvedMemberAccess>(
						location, unkType(), exp, memberName);
				continue;
			}

			TRY(arguments, argumentExpressionList());
			EXPECT(Token::RPar);
			arguments->insert(arguments->begin(), std::move(exp));

			auto ref = builder.create<mlir::rlc::UnresolvedReference>(
					location, unkType(), memberName, templateArguments);

			exp = builder
								.create<mlir::rlc::CallOp>(
										callLoc, unkType(), ref->getResult(0), true, *arguments)
								.getResult(0);
			continue;
		}
		break;
	}
	return exp;
}

/**
 * unaryExpression : postFixExpression | unaryOperator unaryExpression
 */
Expected<mlir::Value> Parser::unaryExpression()
{
	auto location = getCurrentSourcePos();
	if (accept<Token::Plus>())
	{
		TRY(exp, unaryExpression());
		return std::move(*exp);
	}

	if (accept<Token::Minus>())
	{
		TRY(exp, unaryExpression());
		return builder.create<mlir::rlc::MinusOp>(location, unkType(), *exp);
	}

	if (accept<Token::Tilde>())
	{
		TRY(exp, unaryExpression());
		return builder.create<mlir::rlc::BitNotOp>(location, unkType(), *exp);
	}

	if (accept<Token::ExMark>())
	{
		TRY(exp, unaryExpression());
		return builder.create<mlir::rlc::NotOp>(location, unkType(), *exp);
	}

	return canCallExpression();
}

/**
 * multicativeExpression : unaryExpression | multiplicativeExpresion ('*' | '%'
 * | '/') unaryExpression
 */
Expected<mlir::Value> Parser::multyplicativeExpression()
{
	TRY(exp, unaryExpression());

	while (true)
	{
		auto location = getCurrentSourcePos();
		if (accept<Token::Mult>())
		{
			TRY(rhs, unaryExpression());
			*exp = builder.create<mlir::rlc::MultOp>(location, unkType(), *exp, *rhs);
		}
		else if (accept<Token::Divide>())
		{
			TRY(rhs, unaryExpression());
			*exp = builder.create<mlir::rlc::DivOp>(location, unkType(), *exp, *rhs);
		}
		else if (accept<Token::Module>())
		{
			TRY(rhs, unaryExpression());
			*exp = builder.create<mlir::rlc::ReminderOp>(
					location, unkType(), *exp, *rhs);
		}
		else
			return std::move(*exp);
	}
}

/**
 * additiveExpression : multiplicativeExpression | additiveExpression ('+' |
 * '-')multiplicativeExpression
 */
Expected<mlir::Value> Parser::additiveExpression()
{
	TRY(exp, multyplicativeExpression());

	auto location = getCurrentSourcePos();
	while (true)
	{
		if (accept<Token::Plus>())
		{
			TRY(rhs, multyplicativeExpression());
			*exp = builder.create<mlir::rlc::AddOp>(location, *exp, *rhs);
		}
		else if (accept<Token::Minus>())
		{
			TRY(rhs, multyplicativeExpression());
			*exp = builder.create<mlir::rlc::SubOp>(location, *exp, *rhs);
		}
		else
			return std::move(*exp);
	}
}

/**
 * orExpression : shiftExpression (('<' | '>' | '<=' | '>=')
 * relationalExpression)*
 */
Expected<mlir::Value> Parser::relationalExpression()
{
	TRY(exp, additiveExpression());

	auto location = getCurrentSourcePos();
	if (accept<Token::LAng>())
	{
		if (accept<Token::LAng>())
		{
			TRY(rhs, additiveExpression());
			return builder.create<mlir::rlc::LeftShiftOp>(
					location, unkType(), *exp, *rhs);
		}
		TRY(rhs, relationalExpression());
		return builder.create<mlir::rlc::LessOp>(location, unkType(), *exp, *rhs);
	}
	if (accept<Token::RAng>())
	{
		if (accept<Token::RAng>())
		{
			TRY(rhs, additiveExpression());
			return builder.create<mlir::rlc::RightShiftOp>(
					location, unkType(), *exp, *rhs);
		}

		TRY(rhs, relationalExpression());
		return builder.create<mlir::rlc::GreaterOp>(
				location, unkType(), *exp, *rhs);
	}
	if (accept<Token::GEqual>())
	{
		TRY(rhs, relationalExpression());
		return builder.create<mlir::rlc::GreaterEqualOp>(
				location, unkType(), *exp, *rhs);
	}
	if (accept<Token::LEqual>())
	{
		TRY(rhs, relationalExpression());
		return builder.create<mlir::rlc::LessEqualOp>(
				location, unkType(), *exp, *rhs);
	}
	return std::move(*exp);
}

/**
 * orExpression : relationalExpression (('==' | '!=') relationalExpression)*
 */
Expected<mlir::Value> Parser::equalityExpression()
{
	TRY(exp, relationalExpression());

	auto location = getCurrentSourcePos();
	if (accept<Token::EqualEqual>())
	{
		TRY(rhs, equalityExpression());
		return builder.create<mlir::rlc::EqualOp>(location, *exp, *rhs);
	}
	if (accept<Token::NEqual>())
	{
		TRY(rhs, equalityExpression());
		return builder.create<mlir::rlc::NotEqualOp>(location, *exp, *rhs);
	}
	return std::move(*exp);
}

/**
 * orExpression : equalityExpression ('and' equalityExpression)*
 */
Expected<mlir::Value> Parser::andExpression()
{
	auto preLocation = getCurrentSourcePos();
	// precreate the and, if it is not needed, erase it afterwad
	auto andOp = builder.create<mlir::rlc::ShortCircuitingAnd>(preLocation);

	auto* lhs = builder.createBlock(&andOp.getLhs());
	builder.setInsertionPointToStart(lhs);

	// if we fail or there is not `and`, move all operations before the andOp
	// containg them and erase the andOp
	auto onExitWithoutAnd = [&, this]() {
		while (not lhs->empty())
			lhs->front().moveBefore(andOp);

		builder.setInsertionPointAfter(andOp);
		andOp.erase();
	};

	TRY(exp, equalityExpression(), onExitWithoutAnd());

	auto location = getCurrentSourcePos();
	if (not accept<Token::KeywordAnd>())
	{
		onExitWithoutAnd();
		return *exp;
	}

	// otherwise make sure we are yielding the lhs expression
	builder.create<mlir::rlc::Yield>(getCurrentSourcePos(), *exp);

	// fix the location so that it points to the and token
	andOp->setLoc(location);

	auto* rhs = builder.createBlock(&andOp.getRhs());
	builder.setInsertionPointToStart(rhs);

	// if we have parsed the lhs correctly, then on failure wee need to clean up
	// the rhs . the insertion point must be after the andOp and we must yield
	// something
	auto onExitWithAnd = [&, this](mlir::Value toYield) {
		if (toYield == nullptr)
			toYield = builder.create<mlir::rlc::Constant>(location, false);

		builder.create<mlir::rlc::Yield>(getCurrentSourcePos(), toYield);
		builder.setInsertionPointAfter(andOp);
	};

	TRY(rhsExp, andExpression(), onExitWithAnd(nullptr));
	onExitWithAnd(*rhsExp);

	return andOp;
}

/**
 * orExpression : andExpression ('or' andExpression)*
 */
Expected<mlir::Value> Parser::orExpression()
{
	auto preLocation = getCurrentSourcePos();
	// precreate the and, if it is not needed, erase it afterwad
	auto orOp = builder.create<mlir::rlc::ShortCircuitingOr>(preLocation);

	auto* lhs = builder.createBlock(&orOp.getLhs());
	builder.setInsertionPointToStart(lhs);

	// if we fail or there is not `and`, move all operations before the orOp
	// containg them and erase the orOp
	auto onExitWithoutAnd = [&, this]() {
		while (not lhs->empty())
			lhs->front().moveBefore(orOp);

		builder.setInsertionPointAfter(orOp);
		orOp.erase();
	};

	TRY(exp, andExpression(), onExitWithoutAnd());

	auto location = getCurrentSourcePos();
	if (not accept<Token::KeywordOr>())
	{
		onExitWithoutAnd();
		return *exp;
	}

	// otherwise make sure we are yielding the lhs expression
	builder.create<mlir::rlc::Yield>(getCurrentSourcePos(), *exp);

	// fix the location so that it points to the and token
	orOp->setLoc(location);

	auto* rhs = builder.createBlock(&orOp.getRhs());
	builder.setInsertionPointToStart(rhs);

	// if we have parsed the lhs correctly, then on failure wee need to clean up
	// the rhs . the insertion point must be after the orOp and we must yield
	// something
	auto onExitWithAnd = [&, this](mlir::Value toYield) {
		if (toYield == nullptr)
			toYield = builder.create<mlir::rlc::Constant>(location, false);

		builder.create<mlir::rlc::Yield>(getCurrentSourcePos(), toYield);
		builder.setInsertionPointAfter(orOp);
	};

	TRY(rhsExp, orExpression(), onExitWithAnd(nullptr));
	onExitWithAnd(*rhsExp);

	return orOp;
}

Expected<mlir::Value> Parser::bitWiseAndExpression()
{
	auto location = getCurrentSourcePos();
	TRY(lhs, orExpression());

	while (accept<Token::KeywordBitAnd>())
	{
		TRY(rhs, orExpression());
		*lhs = builder.create<mlir::rlc::BitAndOp>(location, *lhs, *rhs);
	}
	return *lhs;
}

Expected<mlir::Value> Parser::bitWiseXorExpression()
{
	auto location = getCurrentSourcePos();
	TRY(lhs, bitWiseAndExpression());

	while (accept<Token::KeywordBitXor>())
	{
		TRY(rhs, bitWiseAndExpression());
		*lhs = builder.create<mlir::rlc::BitXorOp>(location, *lhs, *rhs);
	}
	return *lhs;
}

Expected<mlir::Value> Parser::bitWiseOrExpression()
{
	auto location = getCurrentSourcePos();
	TRY(lhs, bitWiseXorExpression());

	while (accept<Token::VerticalPipe>())
	{
		TRY(rhs, bitWiseXorExpression());
		*lhs = builder.create<mlir::rlc::BitOrOp>(location, *lhs, *rhs);
	}
	return *lhs;
}

Expected<mlir::Value> Parser::expression()
{
	auto result = bitWiseOrExpression();

	return result;
}

/**
 * ClassField : TypeUse Identifier
 */
llvm::Expected<mlir::rlc::ClassFieldDeclarationAttr> Parser::classField()
{
	TRY(shugarType, singleTypeUse());
	EXPECT(Token::Identifier);
	if (accept<Token::Dot>())
	{
		EXPECT(Token::Dot);
		EXPECT(Token::Dot);
		*shugarType = shugarType->replaceType(
				mlir::rlc::PackExpansionType::get(ctx, shugarType->getType()));
	}
	return mlir::rlc::ClassFieldDeclarationAttr::get(
			lIdent, shugarType->getType(), *shugarType);
}

/**
 * ClassDeclaration : Ent[templateArguments] Identifier Colons Newline+ Indent
 * (classField Newline | functionDefinition)* Deindent
 */
llvm::Expected<mlir::rlc::ClassDeclaration> Parser::classDeclaration()
{
	auto location = getCurrentSourcePos();
	auto insertionPoint = builder.saveInsertionPoint();
	EXPECT(Token::KeywordClass);
	SmallVector<mlir::Type, 3> templateParameters;
	llvm::SmallVector<mlir::Attribute, 4> typeRanges;
	if (current == Token::LAng)
	{
		TRY(parameters, templateArguments());
		for (auto type : std::move(*parameters))
			templateParameters.push_back(type);
		typeRanges = templateTypeRanges;
	}

	auto startLocation = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
	EXPECT(Token::Identifier);
	string name = lIdent;
	auto endLocation = mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos());
	auto tokenLocation =
			mlir::rlc::SourceRangeAttr::get(startLocation, endLocation);
	EXPECT(Token::Colons);

	TRY(classComment, endOfLine());
	EXPECT(Token::Indent);

	mlir::Region region;
	auto* bb = builder.createBlock(&region);
	builder.setInsertionPointToStart(bb);

	const auto on_exit = [&]() -> mlir::rlc::ClassDeclaration {
		builder.restoreInsertionPoint(insertionPoint);
		auto toReturn = builder.create<mlir::rlc::ClassDeclaration>(
				location,
				unkType(),
				builder.getStringAttr(name),
				builder.getTypeArrayAttr(templateParameters),
				tokenLocation);

		toReturn.getBody().takeBody(region);
		if (not typeRanges.empty())
			toReturn->setAttr(
					"template_type_ranges", builder.getArrayAttr(typeRanges));
		mlir::rlc::setInlineComment(toReturn, *classComment);

		return toReturn;
	};

	while (acceptEndOfLine())
		;

	while (!accept<Token::Deindent>())
	{
		if (current == Token::KeywordComment)
		{
			TRY(c, comment());
		}
		else if (current == Token::KeywordFun or current == Token::KeywordGen)
		{
			TRY(f, functionDefinition(true), on_exit());
		}
		else if (accept(Token::AnnotationIntroducer))
		{
			TRY(f, annotatedFunction(true), on_exit());
		}
		else if (accept<Token::KeywordPass>())
		{
		}
		else
		{
			auto loc = getCurrentSourcePos();
			TRY(field, classField(), on_exit());
			auto created = builder.createClassFieldDeclaration(loc, *field);
			TRY(fieldComment, endOfLine(), on_exit());
			mlir::rlc::setInlineComment(created, *fieldComment);
		}
		while (acceptEndOfLine())
			;
	}

	return on_exit();
}

/**
 * expressionStatement : expression (= expression)? '\n'
 */
llvm::Expected<mlir::rlc::ExpressionStatement> Parser::expressionStatement()
{
	auto location = getCurrentSourcePos();
	auto expStatement = builder.create<mlir::rlc::ExpressionStatement>(location);

	auto pos = builder.saveInsertionPoint();
	builder.createBlock(&expStatement.getBody());

	auto onExit = [&, this]() {
		builder.create<mlir::rlc::Yield>(getCurrentSourcePos());
		builder.restoreInsertionPoint(pos);
	};

	if (current == Token::KeywordFree)
	{
		TRY(_, builtinFree(), onExit());
	}
	else if (current == Token::KeywordDestroy)
	{
		TRY(_, builtinDestroy(), onExit());
	}
	else if (current == Token::KeywordContstruct)
	{
		TRY(_, builtinConstruct(), onExit());
	}
	else if (current == Token::KeywordAssert)
	{
		TRY(_, assertStatement(), onExit());
	}
	else
	{
		TRY(exp, expression(), onExit());
		auto locAssign = getCurrentSourcePos();
		if (accept<Token::Equal>())
		{
			TRY(rightHand, expression(), onExit());
			builder.create<mlir::rlc::AssignOp>(locAssign, *exp, *rightHand);
		}
	}

	onExit();
	TRY(comment, endOfLine(), onExit());
	mlir::rlc::setInlineComment(expStatement, *comment);

	return expStatement;
}

/**
 * requirementList: "{" expression ( ',' expression) * "}"
 */
llvm::Expected<bool> Parser::requirementList()
{
	if (!accept<Token::LBracket>())
	{
		builder.create<mlir::rlc::Yield>(getCurrentSourcePos());
		return false;
	}

	mlir::rlc::ShortCircuitingAnd lastAnd = nullptr;

	auto location = getCurrentSourcePos();
	auto insertionPoint = builder.saveInsertionPoint();
	auto onExit = [&]() {
		mlir::rlc::Yield lastAndYield = nullptr;

		// if we faild to parse and there is no yield, just create one returning
		// false.
		if (lastAnd.getLhs().front().empty() or
				!mlir::isa<mlir::rlc::Yield>(lastAnd.getLhs().front().back()))
		{
			auto toYield = builder.create<mlir::rlc::Constant>(location, false);
			lastAndYield = builder.create<mlir::rlc::Yield>(
					location, mlir::ValueRange{ toYield });
		}
		else
		{
			lastAndYield =
					mlir::cast<mlir::rlc::Yield>(lastAnd.getLhs().front().back());
		}

		lastAnd.replaceAllUsesWith(lastAndYield

																	 .getArguments()[0]);
		lastAndYield.erase();
		while (!lastAnd.getLhs().front().empty())
			lastAnd.getLhs().front().front().moveBefore(lastAnd);

		lastAnd.erase();
		builder.restoreInsertionPoint(insertionPoint);
	};

	// constructs a patter such as (and x, (and y, (and z, <empty>))) and then it
	// remove the inner most and turning into (and x, (and y, z))
	do
	{
		auto location = getCurrentSourcePos();
		lastAnd = builder.create<mlir::rlc::ShortCircuitingAnd>(location);
		builder.create<mlir::rlc::Yield>(
				getCurrentSourcePos(), mlir::ValueRange{ lastAnd });

		auto lhs = builder.createBlock(&lastAnd.getLhs());

		TRY(rest, expression(), onExit());
		auto condition = builder.create<mlir::rlc::ConditionOp>(
				(*rest).getLoc(), *rest);
		builder.create<mlir::rlc::Yield>(
				getCurrentSourcePos(), mlir::ValueRange{ condition });

		auto rhs = builder.createBlock(&lastAnd.getRhs());

	} while (accept<Token::Comma>());

	EXPECT(Token::RBracket, onExit());
	auto end = getLastTokenEndPos();
	onExit();
	// the formatter reads the end of the requirements from here
	builder.getBlock()->getTerminator()->setLoc(end);

	return true;
}

/**
 * subActionStatement: subaction (*)? ("(" argumentExpressionList ")")?
 * (`ident` =)? expression \n \n
 */
llvm::Expected<mlir::rlc::SubActionStatement> Parser::subActionStatement()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordSubAction);

	bool runOnce = not accept<Token::Mult>();

	llvm::SmallVector<mlir::Value, 3> expressions;
	auto insertionPoint = builder.saveInsertionPoint();

	mlir::Region forwardedArgsRegion;
	mlir::Region bodyRegion;
	std::string name;
	mlir::rlc::Comment maybeComment = nullptr;

	auto onExit = [&, this](bool success) -> mlir::rlc::SubActionStatement {
		builder.restoreInsertionPoint(insertionPoint);
		if (not success)
		{
			// what was read stays, for the suggestions of the language server
			for (auto* region : { &forwardedArgsRegion, &bodyRegion })
				for (auto& block : *region)
					while (not block.empty() and
								 not block.front().hasTrait<mlir::OpTrait::IsTerminator>())
					{
						auto* op = &block.front();
						op->remove();
						builder.insert(op);
					}
			return nullptr;
		}
		auto operation =
				builder.create<mlir::rlc::SubActionStatement>(location, name, runOnce);
		operation.getBody().takeBody(bodyRegion);
		operation.getForwardedArgs().takeBody(forwardedArgsRegion);
		mlir::rlc::setInlineComment(operation, maybeComment);
		return operation;
	};

	builder.createBlock(&forwardedArgsRegion);
	if (accept<Token::LPar>())
	{
		TRY(list, argumentExpressionList(), onExit(false));
		expressions = *list;
		EXPECT(Token::RPar, onExit(false));
	}
	builder.create<mlir::rlc::Yield>(getCurrentSourcePos(), expressions);
	builder.createBlock(&bodyRegion);
	TRY(exp, expression(), onExit(false));
	auto maybeName =
			mlir::dyn_cast<mlir::rlc::UnresolvedReference>(*exp->getDefiningOp());
	if (!maybeName or not accept(Token::Equal))
	{
		llvm::SmallVector<mlir::Value, 4> expressions;
		expressions.push_back(*exp);
		while (accept<Token::Comma>())
		{
			TRY(exp, expression(), onExit(false));
			expressions.push_back(*exp);
		}

		TRY(comment, endOfLine(), onExit(false));
		maybeComment = *comment;
		builder.create<mlir::rlc::Yield>(getCurrentSourcePos(), expressions);
		return onExit(true);
	}

	name = maybeName.getName();
	(*exp).getDefiningOp()->erase();

	builder.setInsertionPointToStart(&bodyRegion.front());
	TRY(body, expression(), onExit(false));
	TRY(comment, endOfLine(), onExit(false));
	maybeComment = *comment;
	builder.create<mlir::rlc::Yield>(
			getCurrentSourcePos(), mlir::ValueRange(*body));

	return onExit(true);
}

llvm::Expected<mlir::rlc::ActionsStatement> Parser::actionsStatement()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordActions);
	EXPECT(Token::Colons);
	TRY(comment, endOfLine());
	EXPECT(Token::Indent);

	llvm::SmallVector<llvm::SmallVector<mlir::Operation*, 2>, 4> ops;

	// The comments between the statements are kept with them, or they would stay
	// before the whole statement. The ones right before an act go with that act.
	llvm::SmallVector<mlir::Operation*, 2> comments;
	while (true)
	{
		while (current == Token::KeywordComment or current == Token::Newline)
		{
			TRY(written, endOfLine());
			if (*written != nullptr)
				comments.push_back(*written);
		}

		bool atEnd = accept<Token::Deindent>();
		if (ops.empty() or (not atEnd and current == Token::KeywordAction))
			ops.push_back({});
		llvm::append_range(ops.back(), comments);
		comments.clear();
		if (atEnd)
			break;

		TRY(op, statement());
		ops.back().push_back(*op);
	}

	auto statements =
			builder.create<mlir::rlc::ActionsStatement>(location, ops.size());

	mlir::rlc::setInlineComment(statements, *comment);

	for (size_t i = 0; i < ops.size(); i++)
	{
		auto* bb = builder.createBlock(
				&statements.getActions()[i], statements.getActions()[i].begin());
		for (auto* op : ops[i])
			op->moveBefore(bb, bb->end());

		// there are none while the first act is being written
		if (ops[i].empty() or
				not mlir::isa<mlir::rlc::Yield, mlir::rlc::ReturnStatement>(
						ops[i].back()))
		{
			builder.setInsertionPointToEnd(bb);
			builder.create<mlir::rlc::Yield>(
					ops[i].empty() ? location : ops[i].back()->getLoc());
		}
	}
	builder.setInsertionPointAfter(statements);

	return statements;
}

/**
 * actionStatement : actionDeclaration '\n'
 */
llvm::Expected<mlir::rlc::ActionStatement> Parser::actionStatement()
{
	TRY(op, actionDeclaration(false));
	auto action = llvm::cast<mlir::rlc::ActionStatement>(*op);

	auto pos = builder.saveInsertionPoint();
	auto onExit = [&, this]() { builder.restoreInsertionPoint(pos); };

	llvm::SmallVector<mlir::Location> locs;
	for (size_t i = 0; i < action.getResults().size(); i++)
		locs.push_back(action->getLoc());

	builder.createBlock(
			&action.getPrecondition(), {}, action.getResults().getTypes(), locs);
	TRY(list, requirementList(), onExit());

	TRY(comment, endOfLine(), onExit());
	mlir::rlc::setInlineComment(action, *comment);
	onExit();

	return action;
}

/**
 * ifStatement : if expression ':\nindent statementList ( else ifStatement |
 * else ':\n' statementList )?
 */
llvm::Expected<mlir::rlc::IfStatement> Parser::ifStatement()
{
	auto location = getCurrentSourcePos();
	auto expStatement = builder.create<mlir::rlc::IfStatement>(location);
	auto pos = builder.saveInsertionPoint();

	EXPECT(Token::KeywordIf);
	auto* condB = builder.createBlock(&expStatement.getCondition());
	auto* trueB = builder.createBlock(&expStatement.getTrueBranch());
	auto* elseB = builder.createBlock(&expStatement.getElseBranch());

	auto onExit = [&, this](mlir::Value condExp) {
		builder.setInsertionPointToEnd(condB);

		if (condExp == nullptr)
			condExp =
					builder.create<mlir::rlc::Constant>(getCurrentSourcePos(), false);
		auto yieldLoc = getCurrentSourcePos();
		builder.create<mlir::rlc::Yield>(yieldLoc, mlir::ValueRange(condExp));

		builder.setInsertionPointToEnd(trueB);
		emitYieldIfNeeded(getCurrentSourcePos());

		builder.setInsertionPointToEnd(elseB);
		emitYieldIfNeeded(
				elseB->empty() ? trueB->back().getLoc() : elseB->back().getLoc());

		builder.restoreInsertionPoint(pos);
	};

	builder.setInsertionPointToStart(condB);

	TRY(exp, expression(), onExit(nullptr));
	EXPECT(Token::Colons, onExit(*exp));

	TRY(commentCond, endOfLine(), onExit(*exp));
	mlir::rlc::setInlineComment(expStatement, *commentCond);

	builder.setInsertionPointToStart(trueB);
	TRY(tBranch, statementList(), onExit(*exp));

	builder.setInsertionPointToStart(elseB);
	if (accept<Token::KeywordElse>())
	{
		if (current == Token::KeywordIf)
		{
			TRY(fBranch, ifStatement(), onExit(*exp));
		}
		else
		{
			EXPECT(Token::Colons, onExit(*exp));
			TRY(commentElse, endOfLine(), onExit(*exp));
			if (*commentElse and not commentElse->getText().empty())
			{
				expStatement->setAttr("else_comment", commentElse->getTextAttr());
				commentElse->erase();
			}
			TRY(fBranch, statementList(), onExit(*exp));
		}
	}

	onExit(*exp);
	return expStatement;
}

/**
 * forFieldStatment:  `in` expression ':\n' statementList
 */
Expected<mlir::rlc::ForLoopStatement> Parser::forLoopStatement(
		llvm::StringRef varName)
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordIn);
	auto pos = builder.saveInsertionPoint();
	mlir::Region expBB;
	auto* expBlock = builder.createBlock(&expBB, expBB.begin());
	TRY(exp, expression());
	builder.create<mlir::rlc::Yield>(location, mlir::ValueRange({ *exp }));

	EXPECT(Token::Colons);
	TRY(comment, endOfLine());

	mlir::Region region;
	auto* block = builder.createBlock(&region, region.begin());
	builder.setInsertionPointToStart(block);

	TRY(list, statementList());
	builder.restoreInsertionPoint(pos);
	auto forLoop = builder.createForLoopStatement(location);
	mlir::rlc::setInlineComment(forLoop, *comment);
	forLoop.getBody().takeBody(region);
	forLoop.getRangeExpression().takeBody(expBB);
	builder.setInsertionPointToEnd(&forLoop.getBody().front());

	// a body that ends with a return already has its terminator
	emitYieldIfNeeded(location);
	builder.setInsertionPointToStart(&forLoop.getBody().front());
	builder.createForLoopVarDeclOp(
			location, mlir::rlc::UnknownType::get(builder.getContext()), varName);
	builder.setInsertionPointAfter(forLoop);
	return forLoop;
}

/**
 * forFieldStatment: `for` ident (`,` ident)* `of` expression (`,` expression)*
 * ':\n' statementList
 */
Expected<mlir::Operation*> Parser::forFieldStatement()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordFor);

	llvm::SmallVector<std::string, 2> names;
	llvm::SmallVector<llvm::StringRef, 2> namesRef;
	llvm::SmallVector<mlir::Value, 2> values;

	do
	{
		EXPECT(Token::Identifier);
		names.push_back(lIdent);
	} while (accept<Token::Comma>());

	for (auto& name : names)
		namesRef.push_back(name);

	if (current == Token::KeywordIn)
	{
		if (names.size() != 1)
		{
			return make_error<RlcError>(
					"For loops can only declare a single induction variable",
					RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
					location);
		}
		TRY(forLoop, forLoopStatement(names[0]));
		return *forLoop;
	}

	EXPECT(Token::KeywordOf);

	auto expStatement = builder.create<mlir::rlc::ForFieldStatement>(
			location, builder.getStrArrayAttr(namesRef));

	auto pos = builder.saveInsertionPoint();

	llvm::SmallVector<mlir::Type, 2> introducedTypes;
	llvm::SmallVector<mlir::Location, 2> locations;
	for (auto name : names)
	{
		auto templateParameter = mlir::rlc::TemplateParameterType::get(
				builder.getContext(),
				(Twine("implicit_template_") + Twine(currentTemplateTypeIndex++)).str(),
				nullptr,
				mlir::Type());

		introducedTypes.push_back(templateParameter);
		locations.push_back(location);
	}
	auto* bodyB = builder.createBlock(
			&expStatement.getBody(),
			expStatement.getBody().end(),
			introducedTypes,
			locations);

	auto* condB = builder.createBlock(&expStatement.getCondition());

	auto onExit = [&, this]() {
		builder.setInsertionPointToEnd(condB);
		builder.create<mlir::rlc::Yield>(location, values);

		builder.setInsertionPointToEnd(bodyB);
		emitYieldIfNeeded(
				bodyB->empty() ? expStatement.getLoc() : bodyB->back().getLoc());
		builder.restoreInsertionPoint(pos);
	};

	do
	{
		TRY(exp, expression(), onExit());
		values.push_back(*exp);
	} while (accept<Token::Comma>());

	EXPECT(Token::Colons, onExit());
	TRY(comment, endOfLine(), onExit());
	mlir::rlc::setInlineComment(expStatement, *comment);

	builder.setInsertionPointToStart(bodyB);
	TRY(statLis, statementList(), onExit());

	onExit();
	return expStatement;
}

/**
 * whileStatement : While exp ':\n' statementList
 */
Expected<mlir::rlc::WhileStatement> Parser::whileStatement()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordWhile);

	auto expStatement = builder.create<mlir::rlc::WhileStatement>(location);
	auto pos = builder.saveInsertionPoint();

	auto* bodyB = builder.createBlock(&expStatement.getBody());
	auto* condB = builder.createBlock(&expStatement.getCondition());

	auto onExit = [&, this](mlir::Value exp) {
		builder.setInsertionPointToEnd(condB);
		if (exp == nullptr)
			exp = builder.create<mlir::rlc::Constant>(getCurrentSourcePos(), false);
		builder.create<mlir::rlc::Yield>(
				getLastTokenEndPos(), mlir::ValueRange({ exp }));
		builder.setInsertionPointToEnd(bodyB);
		emitYieldIfNeeded(bodyB->empty() ? location : bodyB->back().getLoc());
		builder.restoreInsertionPoint(pos);
	};

	TRY(exp, expression(), onExit(nullptr));
	EXPECT(Token::Colons, onExit(*exp));

	TRY(comment, endOfLine(), onExit(*exp));
	mlir::rlc::setInlineComment(expStatement, *comment);

	builder.setInsertionPointToStart(bodyB);
	TRY(statLis, statementList(), onExit(*exp));

	onExit(*exp);

	return expStatement;
}

/**
 * breakStatement : break '\n'
 */
Expected<mlir::rlc::BreakStatement> Parser::breakStatement()
{
	auto location = getCurrentSourcePos();

	EXPECT(Token::KeywordBreak);
	TRY(comment, endOfLine());
	auto toReturn = builder.create<mlir::rlc::BreakStatement>(location);
	mlir::rlc::setInlineComment(toReturn, *comment);
	builder.createBlock(&toReturn.getOnEnd());
	builder.create<mlir::rlc::Yield>(location);
	builder.setInsertionPointAfter(toReturn);

	return toReturn;
}

/**
 * continueStatement: break '\n'
 */
Expected<mlir::rlc::ContinueStatement> Parser::continueStatement()
{
	auto location = getCurrentSourcePos();

	EXPECT(Token::KeywordContinue);

	TRY(comment, endOfLine());
	auto toReturn = builder.create<mlir::rlc::ContinueStatement>(location);
	mlir::rlc::setInlineComment(toReturn, *comment);

	builder.createBlock(&toReturn.getOnEnd());
	builder.create<mlir::rlc::Yield>(location);
	builder.setInsertionPointAfter(toReturn);

	return toReturn;
}

/**
 * returnStatement : return [expression] '\n'
 */
Expected<mlir::Operation*> Parser::returnStatement()
{
	auto location = getCurrentSourcePos();
	if (parsingTypeReturningFunction)
	{
		EXPECT(Token::KeywordReturn);
		TRY(returned, singleTypeUse());
		auto statement = builder.create<mlir::rlc::ReturnTypeStatement>(
				location, returned->getType(), *returned);
		TRY(comment, endOfLine());
		mlir::rlc::setInlineComment(statement, *comment);
		return statement.getOperation();
	}
	auto expStatement =
			builder.create<mlir::rlc::ReturnStatement>(location, unkType());

	auto pos = builder.saveInsertionPoint();
	builder.createBlock(&expStatement.getBody());

	EXPECT(Token::KeywordReturn);
	auto onExit = [&, this](mlir::Value toReturn) {
		builder.create<mlir::rlc::Yield>(
				getCurrentSourcePos(),
				!toReturn ? mlir::ValueRange() : mlir::ValueRange({ toReturn }));
		builder.restoreInsertionPoint(pos);
	};

	if (current == Token::KeywordComment or current == Token::Newline)
	{
		TRY(comment, endOfLine(), onExit(nullptr));
		mlir::rlc::setInlineComment(expStatement, *comment);
		onExit(nullptr);
		return expStatement.getOperation();
	}

	TRY(exp, expression(), onExit(nullptr));

	TRY(comment, endOfLine(), onExit(*exp));
	mlir::rlc::setInlineComment(expStatement, *comment);
	onExit(*exp);
	return expStatement.getOperation();
}

/**
 * staticPrintStatement : `static_print` `(` (`type` type_use | expression) `)`
 */
Expected<mlir::Operation*> Parser::staticPrintStatement()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordStaticPrint);
	EXPECT(Token::LPar);
	auto statement =
			builder.create<mlir::rlc::StaticPrintOp>(location, nullptr, nullptr);
	if (accept<Token::KeywordType>())
	{
		TRY(printed, singleTypeUse());
		statement.setPrintedTypeAttr(mlir::TypeAttr::get(printed->getType()));
		statement.setShugarizedTypeAttr(*printed);
	}
	else
	{
		auto pos = builder.saveInsertionPoint();
		builder.createBlock(&statement.getBody());
		TRY(exp, expression(), builder.restoreInsertionPoint(pos));
		builder.create<mlir::rlc::Yield>(location, mlir::ValueRange({ *exp }));
		builder.restoreInsertionPoint(pos);
	}
	EXPECT(Token::RPar);
	TRY(comment, endOfLine());
	mlir::rlc::setInlineComment(statement, *comment);
	return statement.getOperation();
}

/**
 * assertStatements : assert`(` expression `,` strlit`)`'\n'
 */
Expected<mlir::rlc::AssertOp> Parser::assertStatement()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordAssert);
	EXPECT(Token::LPar);
	TRY(exp, expression());
	EXPECT(Token::Comma);
	EXPECT(Token::String);
	// a comment after the assert would overwrite the string of the lexer
	std::string message = lString;
	EXPECT(Token::RPar);
	return builder.create<mlir::rlc::AssertOp>(location, *exp, message);
}

Expected<mlir::Operation*> Parser::statement()
{
	auto* block = builder.getBlock();
	auto parsed = anyStatement();
	// the statement may have been left half written, in a block of its own
	if (not parsed)
		builder.setInsertionPointToEnd(block);
	return parsed;
}

Expected<mlir::Operation*> Parser::anyStatement()
{
	if (current == Token::KeywordAction)
		return actionStatement();

	if (current == Token::KeywordIf)
		return ifStatement();

	if (current == Token::KeywordReturn)
		return returnStatement();

	if (current == Token::KeywordStaticPrint)
		return staticPrintStatement();

	if (current == Token::KeywordBreak)
		return breakStatement();

	if (current == Token::KeywordContinue)
		return continueStatement();

	if (current == Token::KeywordSubAction)
		return subActionStatement();

	if (current == Token::KeywordWhile)
		return whileStatement();

	if (current == Token::KeywordUsing)
		return usingTypeStatement();

	if (current == Token::KeywordActions)
	{
		TRY(f, actionsStatement());
		return *f;
	}

	if (current == Token::KeywordFor)
		return forFieldStatement();

	if (current == Token::KeywordLet || current == Token::KeywordRef ||
			current == Token::KeywordFrame)
		return declarationStatement();

	if (current == Token::Indent)
	{
		auto location = getCurrentSourcePos();
		auto list = builder.create<mlir::rlc::StatementList>(location);
		builder.createBlock(&list.getBody());
		builder.setInsertionPointToStart(&list.getBody().front());
		auto onExit = [&, this]() {
			emitYieldIfNeeded(location);
			builder.setInsertionPointAfter(list);
		};
		TRY(dc, statementList(), onExit());
		onExit();
		return list;
	}

	return expressionStatement();
}

void Parser::removeYieldIfNotNeeded()
{
	auto& ops = builder.getBlock()->getOperations();
	auto size = ops.size();
	if (size == 0)
		return;
	if (not mlir::isa<mlir::rlc::Yield>(ops.back()))
		return;

	builder.getBlock()->back().erase();
	builder.setInsertionPointToEnd(builder.getBlock());
}

void Parser::emitYieldIfNeeded(mlir::Location loc)
{
	if (not builder.getBlock()->empty() and
			builder.getBlock()->back().hasTrait<mlir::OpTrait::IsTerminator>())
		return;

	builder.create<mlir::rlc::Yield>(loc);
}

/**
 * declarationStatement : ('let' | `ref` | `frm`) identifier ['=' expression |
 * ':' type_use
 * ]
 */
Expected<mlir::rlc::DeclarationStatement> Parser::declarationStatement()
{
	auto location = getCurrentSourcePos();
	mlir::Type type = mlir::rlc::UnknownType::get(builder.getContext());
	if (accept<Token::KeywordRef>())
		type = mlir::rlc::ReferenceType::get(type);
	else if (accept<Token::KeywordFrame>())
		type = mlir::rlc::FrameType::get(type);
	else
		EXPECT(Token::KeywordLet);

	EXPECT(Token::Identifier);
	auto name = lIdent;

	auto expStatement =
			builder.create<mlir::rlc::DeclarationStatement>(location, type, name);

	auto pos = builder.saveInsertionPoint();
	builder.createBlock(&expStatement.getBody());

	auto onExit = [&, this](mlir::Value initializer) {
		if (initializer == nullptr)
			initializer =
					builder.create<mlir::rlc::Constant>(getCurrentSourcePos(), false);

		builder.create<mlir::rlc::Yield>(
				getCurrentSourcePos(), mlir::ValueRange({ initializer }));
		builder.restoreInsertionPoint(pos);
	};

	if (accept<Token::Equal>())
	{
		TRY(exp, expression(), onExit(nullptr));

		TRY(comment, endOfLine(), onExit(*exp));
		onExit(*exp);
		mlir::rlc::setInlineComment(expStatement, *comment);

		return expStatement;
	}

	EXPECT(Token::Colons, onExit(nullptr));
	auto typeLoc = getCurrentSourcePos();
	TRY(shugarType, singleTypeUse(), onExit(nullptr));
	auto exp = builder.create<mlir::rlc::ConstructOp>(
			typeLoc, shugarType->getType(), *shugarType);

	TRY(comment, endOfLine(), onExit(exp));
	mlir::rlc::setInlineComment(expStatement, *comment);
	onExit(exp);
	return expStatement;
}

/**
 * statmentList : indent (statement)* deindent
 */
Expected<bool> Parser::statementList()
{
	EXPECT(Token::Indent);
	while (!accept<Token::Deindent>())
	{
		while (acceptEndOfLine())
			;

		TRY(s, statement());
	}

	return true;
}

/**
 * functionTypeUse : [singleTypeUse ("->" singleTypeUse )*]
 */
Expected<mlir::rlc::FunctionUseType> Parser::functionTypeUse()
{
	SmallVector<mlir::Type, 2> tpUse;

	TRY(singleTp, singleTypeUse());
	tpUse.emplace_back(singleTp->getType());
	while (accept<Token::Arrow>())
	{
		TRY(singleTp, singleTypeUse());
		tpUse.emplace_back((*singleTp).getType());
	}

	return mlir::rlc::FunctionUseType::get(ctx, tpUse);
}

/**
 * valueLiteral : ["-"] int64 | ["-"] double | string | "true" | "false"
 *   | "[" [valueLiteral ("," valueLiteral)*] "]"
 *   | ident ["::" ident]
 *   | ident "{" [[ident ":"] valueLiteral ("," [ident ":"] valueLiteral)*] "}"
 *
 * a value written as a template argument. It is checked once the type of the
 * parameter that receives it is known.
 */
Expected<mlir::Attribute> Parser::valueLiteral()
{
	auto i64 = builder.getIntegerType(64);
	if (accept<Token::Minus>())
	{
		if (accept<Token::Int64>())
			return mlir::Attribute(builder.getIntegerAttr(i64, -lInt64));
		EXPECT(Token::Double);
		return mlir::Attribute(builder.getF64FloatAttr(-lDouble));
	}
	if (accept<Token::Int64>())
		return mlir::Attribute(builder.getIntegerAttr(i64, lInt64));
	if (accept<Token::Double>())
		return mlir::Attribute(builder.getF64FloatAttr(lDouble));
	if (accept<Token::String>())
		return mlir::Attribute(builder.getStringAttr(lString));
	if (accept<Token::KeywordTrue>())
		return mlir::Attribute(builder.getBoolAttr(true));
	if (accept<Token::KeywordFalse>())
		return mlir::Attribute(builder.getBoolAttr(false));
	if (accept<Token::LSquare>())
	{
		llvm::SmallVector<mlir::Attribute, 4> elements;
		if (not accept<Token::RSquare>())
		{
			do
			{
				TRY(element, valueLiteral());
				elements.push_back(*element);
			} while (accept<Token::Comma>());
			EXPECT(Token::RSquare);
		}
		return mlir::Attribute(builder.getArrayAttr(elements));
	}
	EXPECT(Token::Identifier);
	return valueLiteralAfterName(lIdent);
}

// the rest of a value literal that starts with a name: a member of an enum or
// a value of a class
Expected<mlir::Attribute> Parser::valueLiteralAfterName(std::string name)
{
	auto empty = builder.getStringAttr("");
	if (accept<Token::ColonsColons>())
	{
		EXPECT(Token::Identifier);
		return mlir::Attribute(mlir::rlc::NameLiteralAttr::get(
				ctx, builder.getStringAttr(name), builder.getStringAttr(lIdent)));
	}
	if (not accept<Token::LBracket>())
		return mlir::Attribute(mlir::rlc::NameLiteralAttr::get(
				ctx, empty, builder.getStringAttr(name)));

	llvm::SmallVector<mlir::Attribute, 4> names;
	llvm::SmallVector<mlir::Attribute, 4> values;
	if (not accept<Token::RBracket>())
	{
		do
		{
			// a name followed by : names the field, otherwise it starts the value
			if (accept<Token::Identifier>())
			{
				std::string first = lIdent;
				if (accept<Token::Colons>())
				{
					names.push_back(builder.getStringAttr(first));
					TRY(value, valueLiteral());
					values.push_back(*value);
					continue;
				}
				names.push_back(empty);
				TRY(value, valueLiteralAfterName(first));
				values.push_back(*value);
				continue;
			}
			names.push_back(empty);
			TRY(value, valueLiteral());
			values.push_back(*value);
		} while (accept<Token::Comma>());
		EXPECT(Token::RBracket);
	}
	return mlir::Attribute(mlir::rlc::StructLiteralAttr::get(
			ctx,
			builder.getStringAttr(name),
			builder.getArrayAttr(names),
			builder.getArrayAttr(values)));
}

/**
 * templateArgument : int64 | valueLiteral | singleTypeUse ["..."]
 *
 * an argument of a template type, or of a call in a type position
 */
Expected<mlir::Type> Parser::templateArgument(bool allowExpansion)
{
	if (accept<Token::Int64>())
		return mlir::rlc::IntegerLiteralType::get(ctx, lInt64);

	// the values that cannot start a type
	if (current == Token::Minus or current == Token::Double or
			current == Token::String or current == Token::KeywordTrue or
			current == Token::KeywordFalse or current == Token::LSquare)
	{
		TRY(literal, valueLiteral());
		return mlir::rlc::UncheckedValueLiteralType::get(ctx, *literal);
	}

	// a name may also start a value, as in Text{...} or Color::red
	valueLiteralAllowed = true;
	TRY(templateParameter, singleTypeUse());
	mlir::Type argument = templateParameter->getType();
	if (allowExpansion and accept<Token::Dot>())
	{
		EXPECT(Token::Dot);
		EXPECT(Token::Dot);
		argument = mlir::rlc::PackExpansionType::get(ctx, argument);
	}
	return argument;
}

/**
 * callTemplateArguments : "<" [templateArgument ("," templateArgument)*] ">"
 */
Expected<mlir::ArrayAttr> Parser::callTemplateArguments()
{
	auto begin = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
	llvm::SmallVector<mlir::Attribute, 2> arguments;
	auto add = [&](mlir::Type type) {
		arguments.push_back(
				mlir::rlc::ShugarizedTypeAttr::get(
						ctx,
						mlir::rlc::SourceRangeAttr::get(
								begin, mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos())),
						type));
	};
	EXPECT_OPEN_ANGLE();
	if (acceptCloseAngle())
	{
		add(mlir::rlc::TypePackType::get(ctx, {}));
		return builder.getArrayAttr(arguments);
	}
	do
	{
		begin = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
		TRY(argument, templateArgument(/*allowExpansion=*/true));
		add(*argument);
	} while (accept<Token::Comma>());
	EXPECT_CLOSE_ANGLE();
	return builder.getArrayAttr(arguments);
}

// Returns what brings the parser back to the current token, after having read
// some of those that follow.
std::function<void()> Parser::savePosition()
{
	return [=,
					this,
					lexer = lexer,
					current = current,
					pos = pos,
					lastTokenEndpos = lastTokenEndpos,
					lInt64 = lInt64,
					lDouble = lDouble,
					lIdent = lIdent,
					lString = lString,
					lFormatString = lFormatString]() {
		this->lexer = lexer;
		this->current = current;
		this->pos = pos;
		this->lastTokenEndpos = lastTokenEndpos;
		this->lInt64 = lInt64;
		this->lDouble = lDouble;
		this->lIdent = lIdent;
		this->lString = lString;
		this->lFormatString = lFormatString;
		valueLiteralAllowed = false;
	};
}

/**
 * Reads the template arguments of a call, if the name just read has any. In
 * f<Int>(x) they are those of f, while in a < b they are not: the < starts them
 * only when what follows can be read as such and the > is followed by a (.
 * Otherwise returns null, without consuming anything.
 */
mlir::ArrayAttr Parser::tryCallTemplateArguments()
{
	if (current != Token::LAng)
		return nullptr;
	auto restore = savePosition();
	auto arguments = callTemplateArguments();
	if (arguments and current == Token::LPar)
		return *arguments;
	if (not arguments)
		llvm::consumeError(arguments.takeError());
	restore();
	return nullptr;
}

/**
 * singleNonArrayTypeUse : "(" functionType ")" | "type" | identifier |
 * "OwningPtr<" singleTypeUse ">"
 */
Expected<mlir::rlc::ScalarUseType> Parser::singleNonArrayTypeUse()
{
	// only the start of a template argument may be a value
	bool allowValue = std::exchange(valueLiteralAllowed, false);
	if (accept<Token::LPar>())
	{
		TRY(fType, functionTypeUse());
		EXPECT(Token::RPar);
		return mlir::rlc::ScalarUseType::get(ctx, *fType);
	}

	if (accept<Token::KeywordOwningPtr>())
	{
		EXPECT_OPEN_ANGLE();
		TRY(subType, singleTypeUse());
		EXPECT_CLOSE_ANGLE();
		return mlir::rlc::ScalarUseType::get(
				ctx, mlir::rlc::OwningPtrType::get((*subType).getType()));
	}

	// a value holding a type, usable only at compile time
	if (accept<Token::KeywordType>())
		return mlir::rlc::ScalarUseType::get(ctx, mlir::rlc::TypeType::get(ctx));

	EXPECT(Token::Identifier);
	auto nm = lIdent;
	if (allowValue and
			(current == Token::LBracket or current == Token::ColonsColons))
	{
		TRY(literal, valueLiteralAfterName(nm));
		return mlir::rlc::ScalarUseType::get(
				ctx, mlir::rlc::UncheckedValueLiteralType::get(ctx, *literal));
	}
	if (accept<Token::LPar>())
	{
		llvm::SmallVector<mlir::Type, 2> arguments;
		if (current != Token::RPar)
		{
			do
			{
				// Int parameters receive integer literals, as in grid(Int, 3)
				TRY(argument, templateArgument(/*allowExpansion=*/false));
				arguments.push_back(*argument);
			} while (accept<Token::Comma>());
		}
		EXPECT(Token::RPar);
		return mlir::rlc::ScalarUseType::get(
				ctx, mlir::rlc::TypeCallType::get(ctx, nm, arguments));
	}
	mlir::Type arraySize = mlir::rlc::IntegerLiteralType::get(ctx, 0);
	llvm::SmallVector<mlir::Type, 2> templateParametersTypes;
	if (acceptOpenAngle())
	{
		if (acceptCloseAngle())
			return mlir::rlc::ScalarUseType::get(
					ctx, nm, 0, { mlir::rlc::TypePackType::get(ctx, {}) });
		do
		{
			TRY(argument, templateArgument(/*allowExpansion=*/true));
			templateParametersTypes.push_back(*argument);
		} while (accept<Token::Comma>());
		EXPECT_CLOSE_ANGLE();
	}

	return mlir::rlc::ScalarUseType::get(ctx, nm, 0, templateParametersTypes);
}

/**
 * singleTypeUse : singleNonArrayTypeUse (["["int64"|Ident "]"] )* (|
 * singleTypeUse)*
 */
Expected<mlir::rlc::ShugarizedTypeAttr> Parser::singleTypeUse()
{
	mlir::FileLineColLoc typeBegin =
			mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
	llvm::SmallVector<mlir::Type, 2> seenTypes;

	do
	{
		TRY(typeUse, singleNonArrayTypeUse());

		// A leading field disambiguates a path from an array type. Leave
		// the three dots of a pack expansion to templateArgument.
		auto fieldFollows = [&]() {
			auto lookahead = lexer;
			return current == Token::Dot && lookahead.next() == Token::Identifier;
		};
		if (fieldFollows())
		{
			llvm::SmallVector<mlir::Type> steps{*typeUse};
			while (fieldFollows() || current == Token::LSquare)
			{
				if (accept<Token::Dot>())
				{
					EXPECT(Token::Identifier);
					steps.push_back(mlir::rlc::UncheckedValueLiteralType::get(
							ctx, builder.getStringAttr(lIdent)));
				}
				else
				{
					EXPECT(Token::LSquare);
					EXPECT(Token::Identifier);
					steps.push_back(mlir::rlc::ScalarUseType::get(ctx, lIdent, 0));
					EXPECT(Token::RSquare);
				}
			}
			*typeUse = mlir::rlc::ScalarUseType::get(ctx, "Path", 0, steps);
		}
		while (accept<Token::LSquare>())
		{
			mlir::Type arraySize;
			if (accept<Token::Int64>())
			{
				arraySize = mlir::rlc::IntegerLiteralType::get(ctx, lInt64);
			}
			else
			{
				EXPECT(Token::Identifier);
				arraySize = mlir::rlc::ScalarUseType::get(ctx, lIdent, 0);
			}
			*typeUse =
					mlir::rlc::ScalarUseType::get(ctx, *typeUse, "", arraySize, {});
			EXPECT(Token::RSquare);
		}

		seenTypes.push_back(*typeUse);
	} while (accept<Token::VerticalPipe>());
	auto typeEnd = mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos());

	if (seenTypes.size() == 1)
		return mlir::rlc::ShugarizedTypeAttr::get(
				builder.getContext(),
				mlir::rlc::SourceRangeAttr::get(typeBegin, typeEnd),
				seenTypes.front());

	return mlir::rlc::ShugarizedTypeAttr::get(
			builder.getContext(),
			mlir::rlc::SourceRangeAttr::get(typeBegin, typeEnd),
			mlir::rlc::AlternativeType::get(ctx, seenTypes, ""));
}

Expected<mlir::rlc::FunctionArgumentAttr> Parser::argDeclaration()
{
	if (current == Token::KeywordType)
	{
		auto typeBegin = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
		next();
		mlir::Type kind = mlir::rlc::TypeType::get(ctx);
		if (acceptOpenAngle())
		{
			TRY(pattern, singleTypeUse());
			EXPECT_CLOSE_ANGLE();
			kind = mlir::rlc::TypePatternType::get(ctx, pattern->getType());
		}
		auto typeEnd = mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos());
		auto nameStart = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
		EXPECT(Token::Identifier);
		auto nameEnd = mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos());
		return mlir::rlc::FunctionArgumentAttr::get(
				builder.getContext(),
				lIdent,
				mlir::rlc::SourceRangeAttr::get(nameStart, nameEnd),
				mlir::rlc::ShugarizedTypeAttr::get(
						builder.getContext(),
						mlir::rlc::SourceRangeAttr::get(typeBegin, typeEnd),
						kind));
	}

	auto isFrame = accept<Token::KeywordFrame>();
	bool isCtx = not isFrame && accept<Token::KeywordCtx>();

	TRY(tp, singleTypeUse());
	if (isFrame)
		(*tp) = tp->replaceType(mlir::rlc::FrameType::get((*tp).getType()));
	if (isCtx)
		(*tp) = tp->replaceType(mlir::rlc::ContextType::get((*tp).getType()));
	auto nameStart = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
	EXPECT(Token::Identifier);
	auto nameEnd = mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos());
	auto parName = lIdent;
	return mlir::rlc::FunctionArgumentAttr::get(
			builder.getContext(),
			parName,
			mlir::rlc::SourceRangeAttr::get(nameStart, nameEnd),
			*tp);
}

/**
 * functionDefinition : "(" [argDeclaration ("," argDeclaration)*] ")"
 */
Expected<llvm::SmallVector<mlir::rlc::FunctionArgumentAttr, 3>>
Parser::functionArguments()
{
	EXPECT(Token::LPar);

	llvm::SmallVector<mlir::rlc::FunctionArgumentAttr, 3> args;

	if (current != Token::RPar)
	{
		do
		{
			TRY(arg, argDeclaration());
			args.emplace_back(std::move(*arg));
		} while (accept<Token::Comma>());
	}

	EXPECT(Token::RPar);
	return args;
}

/**
 * templateArguments: "<" parameter ("," parameter)* ">"
 * parameter: ident ident? | ident ("[" int64 "]")+ ident
 *          | ident "..." ident?
 *          | ident "<" templateArgument ("," templateArgument)* ">" "..."?
 * ident a trait before a pack constrains each of its types, as in Widget...
 * Kinds where a trait goes, Exactly<Name> accepts only the class Name
 */
Expected<std::string> Parser::traitName()
{
	EXPECT(Token::Identifier);
	std::string name = lIdent;
	if (name != mlir::rlc::exactlyName or not acceptOpenAngle())
		return name;
	EXPECT(Token::Identifier);
	name = mlir::rlc::exactlyTrait(lIdent);
	EXPECT_CLOSE_ANGLE();
	return name;
}

Expected<llvm::SmallVector<mlir::rlc::UncheckedTemplateParameterType, 2>>
Parser::templateArguments()
{
	llvm::SmallVector<mlir::rlc::UncheckedTemplateParameterType, 2> toReturn;
	llvm::SmallVector<mlir::Attribute, 4> typeRanges;
	EXPECT_OPEN_ANGLE();

	do
	{
		auto typeBegin = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
		TRY(trait, traitName());
		auto first = *trait;
		auto typeRange = [&]() -> mlir::Attribute {
			return mlir::rlc::SourceRangeAttr::get(
					typeBegin, mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos()));
		};
		// a value parameter of an array or alternative type, as in
		// Face[3] Faces or Palette | Rgb Color
		if (current == Token::LSquare or current == Token::VerticalPipe)
		{
			llvm::SmallVector<mlir::Type, 2> alternatives;
			std::string name = first;
			while (true)
			{
				mlir::Type type = mlir::rlc::ScalarUseType::get(ctx, name);
				while (accept<Token::LSquare>())
				{
					// a number, or an Int parameter declared before, as in
					// cls<Int N, Face[N] Faces>
					mlir::Type size;
					if (accept<Token::Identifier>())
						size = mlir::rlc::ScalarUseType::get(ctx, lIdent);
					else
					{
						EXPECT(Token::Int64);
						size = mlir::rlc::IntegerLiteralType::get(ctx, lInt64);
					}
					type = mlir::rlc::ScalarUseType::get(ctx, type, "", size, {});
					EXPECT(Token::RSquare);
				}
				alternatives.push_back(type);
				if (not accept<Token::VerticalPipe>())
					break;
				EXPECT(Token::Identifier);
				name = lIdent;
			}
			mlir::Type type =
					alternatives.size() == 1
							? alternatives.front()
							: mlir::rlc::AlternativeType::get(ctx, alternatives, "");
			typeRanges.push_back(typeRange());
			EXPECT(Token::Identifier);
			toReturn.push_back(
					mlir::rlc::UncheckedTemplateParameterType::get(
							ctx, lIdent, builder.getStringAttr(""), false, type));
			continue;
		}
		// a trait with parameters, as in Deck<Int> T or Deck<Int>... Ts
		if (acceptOpenAngle())
		{
			llvm::SmallVector<mlir::Type, 2> arguments;
			do
			{
				TRY(argument, templateArgument(/*allowExpansion=*/false));
				arguments.push_back(*argument);
			} while (accept<Token::Comma>());
			EXPECT_CLOSE_ANGLE();
			typeRanges.push_back(typeRange());
			bool isPack = accept<Token::Dot>();
			if (isPack)
			{
				EXPECT(Token::Dot);
				EXPECT(Token::Dot);
			}
			EXPECT(Token::Identifier);
			toReturn.push_back(mlir::rlc::UncheckedTemplateParameterType::get(
					ctx,
					lIdent,
					builder.getStringAttr(first),
					isPack,
					mlir::rlc::ScalarUseType::get(ctx, first, 0, arguments)));
			if (isPack)
				break;
			continue;
		}
		auto firstRange = typeRange();
		if (accept<Token::Identifier>())
		{
			typeRanges.push_back(firstRange);
			auto second = lIdent;
			toReturn.push_back(
					mlir::rlc::UncheckedTemplateParameterType::get(
							builder.getContext(), second, builder.getStringAttr(first)));
		}
		else
		{
			bool isPack = accept<Token::Dot>();
			if (isPack)
			{
				EXPECT(Token::Dot);
				EXPECT(Token::Dot);
			}
			std::string trait;
			if (isPack and accept<Token::Identifier>())
			{
				trait = first;
				first = lIdent;
				typeRanges.push_back(firstRange);
			}
			else
				typeRanges.push_back(builder.getUnitAttr());
			toReturn.push_back(
					mlir::rlc::UncheckedTemplateParameterType::get(
							builder.getContext(),
							first,
							builder.getStringAttr(trait),
							isPack));
			if (isPack)
				break;
		}

	} while (accept<Token::Comma>());

	EXPECT_CLOSE_ANGLE();
	templateTypeRanges = std::move(typeRanges);
	return toReturn;
}

Expected<mlir::rlc::FunctionOp> Parser::externFunctionDeclaration()
{
	EXPECT(Token::KeywordExtern);
	TRY(result, functionDeclaration());

	TRY(comment, endOfLine());
	mlir::rlc::setInlineComment(*result, *comment);
	return std::move(*result);
}

/**
 * functionDeclaration : "fun" templateArguments identifier "("
 * [argDeclaration
 * ("," argDeclaration)*] ")" ["->" "ref"? singleTypeUse]
 */
Expected<mlir::rlc::FunctionOp> Parser::functionDeclaration(
		bool templateFunction, bool isMemberFunction)
{
	auto location = getCurrentSourcePos();

	// gen declares a function that returns the String built by the format
	// string that makes up its body
	bool isGenerator = accept<Token::KeywordGen>();
	if (not isGenerator)
		EXPECT(Token::KeywordFun);

	llvm::SmallVector<mlir::Type, 2> templateParameters;
	llvm::SmallVector<mlir::Attribute, 4> typeRanges;
	if (templateFunction and current == Token::LAng)
	{
		TRY(parameters, templateArguments());
		for (auto type : std::move(*parameters))
			templateParameters.push_back(type);
		typeRanges = templateTypeRanges;
	}

	llvm::SmallVector<mlir::rlc::FunctionArgumentAttr, 3> args;
	mlir::Type retType = mlir::rlc::VoidType::get(ctx);
	mlir::rlc::SourceRangeAttr retTypeRange = nullptr;

	EXPECT(Token::Identifier);
	auto nm = lIdent;

	auto onExit = [&]() {
		llvm::SmallVector<mlir::Type, 3> argTypes;
		for (auto arg : args)
			argTypes.push_back(arg.getShugarizedType().getType());

		mlir::rlc::ShugarizedTypeAttr retTypeInfo =
				retTypeRange != nullptr
						? mlir::rlc::ShugarizedTypeAttr::get(retTypeRange, retType)
						: nullptr;

		auto fun = builder.create<mlir::rlc::FunctionOp>(
				location,
				builder.getStringAttr(nm),
				mlir::FunctionType::get(ctx, argTypes, { retType }),
				mlir::rlc::FunctionInfoAttr::get(
						builder.getContext(), args, retTypeInfo),
				isMemberFunction,
				templateParameters);
		if (isGenerator)
			fun->setAttr("generator", builder.getUnitAttr());
		if (not typeRanges.empty())
			fun->setAttr("template_type_ranges", builder.getArrayAttr(typeRanges));
		return fun;
	};
	TRY(_args, functionArguments(), onExit());
	args = std::move(*_args);

	if (isGenerator)
	{
		if (current == Token::Arrow)
			return make_error<RlcError>(
					"a gen always returns a String, it cannot declare a return type",
					RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
					getCurrentSourcePos());
		TRY(stringType, parseEmbeddedType("String", 1, 1), onExit());
		retType = stringType->getType();
		return onExit();
	}

	if (accept<Token::Arrow>())
	{
		if (current == Token::KeywordType)
		{
			auto typeBegin = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
			next();
			auto typeEnd = mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos());
			retType = mlir::rlc::TypeType::get(ctx);
			retTypeRange = mlir::rlc::SourceRangeAttr::get(typeBegin, typeEnd);
			return onExit();
		}
		bool isRef = accept<Token::KeywordRef>();
		TRY(actualRetType, singleTypeUse(), onExit());
		retType = (*actualRetType).getType();
		retTypeRange = (*actualRetType).getLocation();
		if (isRef)
			retType = mlir::rlc::ReferenceType::get(retType);
	}

	return onExit();
}

/**
 * functionDefinition : functionDeclaration ":\n" statementList
 */
static bool isCompileTimeSignature(mlir::FunctionType type)
{
	auto isKind = [](mlir::Type t) {
		return mlir::isa<mlir::rlc::TypeType, mlir::rlc::TypePatternType>(t);
	};
	return llvm::any_of(type.getInputs(), isKind) or
				 llvm::any_of(type.getResults(), isKind);
}

Expected<mlir::Operation*> Parser::functionDefinition(bool isMemberFunction)
{
	auto declarationLocation = getCurrentSourcePos();
	TRY(fun, functionDeclaration(true, isMemberFunction));
	bool isCompileTime = isCompileTimeSignature(fun->getFunctionType());
	if (isCompileTime)
	{
		auto error = [&](llvm::StringRef message) {
			fun->erase();
			return make_error<RlcError>(
					message.str(),
					RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
					declarationLocation);
		};
		if (isMemberFunction)
			return error("compile time functions cannot be member functions");
		if (not fun->getTemplateParameters().empty() &&
				!llvm::any_of(fun->getArgumentTypes(), [](mlir::Type t) {
					return mlir::isa<mlir::rlc::TypePatternType>(t);
				}))
			return error(
					"compile time functions cannot have template parameters, their "
					"type parameters already are compile time values");
	}
	bool returnsType = isCompileTime and mlir::isa<mlir::rlc::TypeType>(
																					 fun->getFunctionType().getResult(0));
	auto previousParsingTypeReturningFunction = parsingTypeReturningFunction;
	parsingTypeReturningFunction = returnsType;
	auto restoreReturnKind = llvm::make_scope_exit([&]() {
		parsingTypeReturningFunction = previousParsingTypeReturningFunction;
	});
	auto location = getCurrentSourcePos();
	auto pos = builder.saveInsertionPoint();
	llvm::SmallVector<mlir::Location, 2> argLocs;
	for (auto arg : fun->getInfo().getArguments())
		argLocs.push_back(arg.getNameLocation().getStart());

	auto* bodyB = builder.createBlock(
			&fun->getBody(), {}, fun->getArgumentTypes(), argLocs);

	auto endBody = [&, this]() {
		builder.setInsertionPointToEnd(bodyB);
		emitYieldIfNeeded(getCurrentSourcePos());
		builder.restoreInsertionPoint(pos);
	};

	auto makeCompileTime = [&, this]() -> mlir::Operation* {
		auto ip = builder.saveInsertionPoint();
		builder.setInsertionPoint(*fun);
		auto compileTimeFun = builder.create<mlir::rlc::CompileTimeFunctionOp>(
				fun->getLoc(),
				fun->getUnmangledName(),
				fun->getInfo(),
				fun->getFunctionType(),
				false);
		if (!fun->getTemplateParameters().empty())
			compileTimeFun->setAttr(
					"pattern_parameters", fun->getTemplateParameters());
		compileTimeFun.getBody().takeBody(fun->getBody());
		if (auto comment = fun->getOperation()->getAttr("comment"))
			compileTimeFun->setAttr("comment", comment);
		if (auto generator = fun->getOperation()->getAttr("generator"))
			compileTimeFun->setAttr("generator", generator);
		builder.restoreInsertionPoint(ip);
		fun->erase();
		return compileTimeFun.getOperation();
	};

	// after an error, what was read is still a valid function
	auto onExit = [&]() {
		endBody();
		if (not isCompileTime)
			return;
		fun->getPrecondition().getBlocks().clear();
		makeCompileTime();
	};

	// the precondition region is optional
	mlir::Region region;
	auto* condB =
			builder.createBlock(&region, {}, fun->getArgumentTypes(), argLocs);
	TRY(list, requirementList(), onExit());
	if (*list)
		fun->getPrecondition().takeBody(region);

	EXPECT(Token::Colons, onExit());

	TRY(comment, endOfLine(), onExit());
	mlir::rlc::setInlineComment(*fun, *comment);

	builder.setInsertionPointToEnd(bodyB);
	if (fun->getOperation()->hasAttr("generator"))
	{
		// the body is a single format string, returned
		EXPECT(Token::Indent, onExit());
		while (acceptEndOfLine())
			;
		auto returnLocation = getCurrentSourcePos();
		if (current != Token::FormatString)
		{
			onExit();
			return make_error<RlcError>(
					"the body of a gen must be a single format string",
					RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
					returnLocation);
		}
		auto statement =
				builder.create<mlir::rlc::ReturnStatement>(returnLocation, unkType());
		auto statementPoint = builder.saveInsertionPoint();
		builder.createBlock(&statement.getBody());
		auto formatString = formatStringExpression();
		if (!formatString)
		{
			builder.create<mlir::rlc::Yield>(returnLocation);
			builder.restoreInsertionPoint(statementPoint);
			onExit();
			return formatString.takeError();
		}
		builder.create<mlir::rlc::Yield>(
				returnLocation, mlir::ValueRange({ *formatString }));
		builder.restoreInsertionPoint(statementPoint);
		while (acceptEndOfLine())
			;
		if (not accept<Token::Deindent>())
		{
			onExit();
			return make_error<RlcError>(
					"the body of a gen must be a single format string",
					RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
					getCurrentSourcePos());
		}
	}
	else
	{
		TRY(body, statementList(), onExit());
	}
	endBody();

	if (not isCompileTime)
		return fun->getOperation();

	if (not fun->getPrecondition().empty())
	{
		fun->erase();
		return make_error<RlcError>(
				"compile time functions cannot have preconditions",
				RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
				declarationLocation);
	}

	return makeCompileTime();
}

/**
 * annotatedFunction : "never_inline" Newline functionDefinition
 *
 * The @ was already read.
 */
Expected<mlir::Operation*> Parser::annotatedFunction(bool isMemberFunction)
{
	auto location = getCurrentSourcePos();
	auto error = [&](llvm::StringRef message, mlir::Location position) {
		return make_error<RlcError>(
				message.str(),
				RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
				position);
	};
	if (not accept<Token::Identifier>() or lIdent != "never_inline")
		return error(
				isMemberFunction
						? "unknown annotation, expected @never_inline"
						: "unknown annotation, expected @classes or @never_inline",
				location);
	TRY(comment, endOfLine());
	if (current != Token::KeywordFun and current != Token::KeywordGen)
		return error(
				"@never_inline must be on the line before a function",
				getCurrentSourcePos());

	TRY(fun, functionDefinition(isMemberFunction));
	if (not mlir::isa<mlir::rlc::FunctionOp>(*fun))
		return error(
				"compile time functions are not part of the compiled program, "
				"@never_inline has no meaning for them",
				location);
	(*fun)->setAttr(mlir::rlc::neverInlineAttrName, builder.getUnitAttr());
	return *fun;
}

/**
 * actionDeclaration : "act" identifier "(" [argDeclaration (","
 * argDeclaration)*] ")" -> Type
 */
Expected<mlir::Operation*> Parser::actionDeclaration(bool actionFunction)
{
	auto location = getCurrentSourcePos();

	EXPECT(Token::KeywordAction);
	return actionSignature(actionFunction, location);
}

Expected<mlir::Operation*> Parser::actionSignature(
		bool actionFunction, mlir::Location location)
{
	EXPECT(Token::Identifier);
	auto nm = lIdent;

	mlir::SmallVector<mlir::rlc::FunctionArgumentAttr, 3> info;

	mlir::Type retType = mlir::rlc::ClassType::getIdentified(ctx, "", {});
	mlir::rlc::SourceRangeAttr retTypeSourceRange = nullptr;
	auto onExit = [&]() -> mlir::Operation* {
		mlir::SmallVector<mlir::Type, 3> argTypes;
		for (auto argument : info)
			argTypes.push_back(argument.getShugarizedType().getType());

		if (actionFunction)
		{
			mlir::rlc::ShugarizedTypeAttr retTypeInfo =
					retTypeSourceRange != nullptr
							? mlir::rlc::ShugarizedTypeAttr::get(retTypeSourceRange, retType)
							: nullptr;

			auto decl = builder.create<mlir::rlc::ActionFunction>(
					location,
					mlir::FunctionType::get(ctx, argTypes, { retType }),
					mlir::rlc::UnknownType::get(builder.getContext()),
					mlir::TypeRange(),
					builder.getStringAttr(nm),
					mlir::rlc::FunctionInfoAttr::get(
							builder.getContext(), info, retTypeInfo));
			auto pos = builder.saveInsertionPoint();
			llvm::SmallVector<mlir::Location> locs;
			for (size_t i = 0; i < decl.getFunctionType().getInputs().size(); i++)
				locs.push_back(decl->getLoc());

			auto* block = builder.createBlock(
					&decl.getBody(), {}, decl.getFunctionType().getInputs(), locs);
			auto* condB = builder.createBlock(
					&decl.getPrecondition(),
					{},
					decl.getFunctionType().getInputs(),
					locs);

			builder.setInsertionPointToStart(block);
			emitYieldIfNeeded(getCurrentSourcePos());
			builder.restoreInsertionPoint(pos);
			return decl;
		}
		else
		{
			auto toReturn = builder.create<mlir::rlc::ActionStatement>(
					location,
					argTypes,
					builder.getStringAttr(nm),
					mlir::rlc::FunctionInfoAttr::get(builder.getContext(), info));
			return toReturn;
		}
	};

	// actionDefinition writes the end of the precondition when there is no error
	auto onError = [&]() {
		auto decl = llvm::dyn_cast<mlir::rlc::ActionFunction>(onExit());
		if (not decl)
			return;
		auto pos = builder.saveInsertionPoint();
		builder.setInsertionPointToEnd(&decl.getPrecondition().front());
		emitYieldIfNeeded(getCurrentSourcePos());
		builder.restoreInsertionPoint(pos);
	};

	TRY(args, functionArguments(), onError());

	info = *args;

	std::string name;
	if (actionFunction)
	{
		EXPECT(Token::Arrow, onError());
		EXPECT(Token::Identifier, onError());
		name = lIdent;
	}
	retType = mlir::rlc::ClassType::getIdentified(ctx, name, {});
	return onExit();
}

/**
 * topLevelAction : "act" templateArguments? actionDefinition
 *                | "act" actionInstance
 */
Expected<mlir::Operation*> Parser::topLevelAction(bool emitClasses)
{
	auto location = getCurrentSourcePos();
	auto error = [&](llvm::StringRef message, mlir::Location position) {
		return make_error<RlcError>(
				message.str(),
				RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
				position);
	};
	EXPECT(Token::KeywordAction);

	if (current != Token::LAng)
	{
		// peek after the name
		bool isInstance = false;
		if (current == Token::Identifier)
		{
			auto restore = savePosition();
			next();
			isInstance = current == Token::Arrow;
			restore();
		}
		mlir::Operation* action;
		if (isInstance)
		{
			TRY(instance, actionInstance(location));
			action = *instance;
		}
		else
		{
			TRY(definition, actionDefinition(location));
			action = *definition;
		}
		if (emitClasses)
			action->setAttr("emit_classes", builder.getBoolAttr(true));
		return action;
	}

	if (emitClasses)
		return error(
				"@classes cannot be on a template action function, write it before "
				"each act NAME -> Type = template<...> that needs them",
				location);
	TRY(parameters, templateArguments());
	llvm::SmallVector<mlir::Type, 2> types(
			parameters->begin(), parameters->end());
	for (auto parameter : *parameters)
		if ((parameter.getValueType() and parameter.getTrait().empty()) or
				parameter.getIsPack())
			return error(
					"the template parameters of an action function can only be types",
					location);

	auto position = builder.saveInsertionPoint();
	auto holder = builder.create<mlir::rlc::ActionTemplate>(
			location, builder.getTypeArrayAttr(types));
	holder->setAttr(
			"template_type_ranges", builder.getArrayAttr(templateTypeRanges));
	builder.createBlock(&holder.getBody());
	auto definition = actionDefinition(location);
	builder.restoreInsertionPoint(position);
	if (not definition)
	{
		// the language server looks at what was read, if the name was there
		if (holder.getBody().front().empty())
			holder.erase();
		return definition.takeError();
	}
	return holder.getOperation();
}

/**
 * actionInstance : identifier "->" identifier "=" identifier
 *                  callTemplateArguments
 *
 * The act was already read.
 */
Expected<mlir::rlc::ActionInstance> Parser::actionInstance(
		mlir::Location location)
{
	auto name =
			[&]() -> Expected<std::pair<std::string, mlir::rlc::SourceRangeAttr>> {
		auto begin = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
		EXPECT(Token::Identifier);
		return std::pair(
				lIdent,
				mlir::rlc::SourceRangeAttr::get(
						begin, mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos())));
	};
	TRY(function, name());
	EXPECT(Token::Arrow);
	TRY(frame, name());
	EXPECT(Token::Equal);
	TRY(action, name());
	TRY(arguments, callTemplateArguments());
	TRY(comment, endOfLine());
	auto instance = builder.create<mlir::rlc::ActionInstance>(
			location,
			function->first,
			frame->first,
			action->first,
			*arguments,
			function->second,
			frame->second,
			action->second);
	mlir::rlc::setInlineComment(instance, *comment);
	return instance;
}

/**
 * actionDefinition : actionSignature ":\n" statementList
 */
Expected<mlir::rlc::ActionFunction> Parser::actionDefinition(
		mlir::Location location)
{
	TRY(op, actionSignature(true, location));
	auto decl = llvm::dyn_cast<mlir::rlc::ActionFunction>(*op);

	auto pos = builder.saveInsertionPoint();

	auto* block = &decl.getBody().front();
	auto* condB = &decl.getPrecondition().front();

	auto onExit = [&, this]() {
		removeYieldIfNotNeeded();
		emitYieldIfNeeded(getCurrentSourcePos());
		builder.restoreInsertionPoint(pos);
	};

	builder.setInsertionPoint(condB, condB->begin());
	TRY(list, requirementList(), onExit());

	builder.setInsertionPoint(block, block->begin());
	EXPECT(Token::Colons, onExit());

	TRY(comment, endOfLine(), onExit());
	mlir::rlc::setInlineComment(decl, *comment);
	TRY(body, statementList(), onExit());
	onExit();
	return decl;
}

/*
 * enumFieldDeclaration: "enum" colons ident (name = expression newline )*
 * deindent
 */
Expected<mlir::rlc::EnumFieldDeclarationOp> Parser::enumFieldDeclaration()
{
	auto loc = getCurrentSourcePos();
	auto pos = builder.saveInsertionPoint();
	auto onExit = [&]() { builder.restoreInsertionPoint(pos); };
	EXPECT(Token::Identifier, onExit());
	auto enumField = lIdent;

	if (not accept(Token::Colons))
	{
		TRY(comment, endOfLine(), onExit());
		auto toReturn =
				builder.create<mlir::rlc::EnumFieldDeclarationOp>(loc, lIdent);
		mlir::rlc::setInlineComment(toReturn, *comment);
		onExit();
		return toReturn;
	}

	auto toReturn =
			builder.create<mlir::rlc::EnumFieldDeclarationOp>(loc, lIdent);
	auto bb = builder.createBlock(&toReturn.getBody());
	TRY(comment, endOfLine(), onExit());
	mlir::rlc::setInlineComment(toReturn, *comment);
	EXPECT(Token::Indent, onExit());

	do
	{
		builder.setInsertionPointToEnd(bb);
		if (acceptEndOfLine())
			continue;
		TRY(type, singleTypeUse(), onExit());
		EXPECT(Token::Identifier, onExit());
		auto current = builder.create<mlir::rlc::EnumFieldExpressionOp>(
				loc, (*type).getType(), lIdent);
		auto* inner = builder.createBlock(&current.getBody());
		builder.setInsertionPointToEnd(inner);

		// a field without its value is not kept
		const auto onError = [&]() {
			current.erase();
			onExit();
		};
		EXPECT(Token::Equal, onError());
		TRY(exp, expression(), onError());
		current->setLoc((*exp).getLoc());

		builder.create<mlir::rlc::Yield>(
				getLastTokenEndPos(), mlir::ValueRange({ *exp }));
		TRY(comment, endOfLine(), onExit());
		mlir::rlc::setInlineComment(current, *comment);
	} while (not accept(Token::Deindent));

	onExit();
	return toReturn;
}

/*
 * enumDeclaration: "enum" ident:\nindent ident(\n indent)*\ndeindent
 */
Expected<mlir::rlc::EnumDeclarationOp> Parser::enumDeclaration()
{
	auto location = getCurrentSourcePos();
	auto pos = builder.saveInsertionPoint();
	EXPECT(Token::KeywordEnum);
	auto startLocation = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
	EXPECT(Token::Identifier);
	auto endLocation = mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos());
	auto tokenLocation =
			mlir::rlc::SourceRangeAttr::get(startLocation, endLocation);
	auto enumName = lIdent;
	EXPECT(Token::Colons);
	TRY(comment, endOfLine());
	EXPECT(Token::Indent);

	mlir::Region region;
	auto* bb = builder.createBlock(&region);
	builder.setInsertionPointToStart(bb);

	const auto onExit = [&]() {
		builder.restoreInsertionPoint(pos);
		auto toReturn = builder.create<mlir::rlc::EnumDeclarationOp>(
				location, enumName, tokenLocation);

		toReturn.getBody().takeBody(region);
		mlir::rlc::setInlineComment(toReturn, *comment);

		return toReturn;
	};

	while (not accept<Token::Deindent>())
	{
		if (acceptEndOfLine())
			continue;
		if (current == Token::KeywordFun)
		{
			TRY(_, functionDefinition(true), onExit());
		}
		else if (accept(Token::AnnotationIntroducer))
		{
			TRY(_, annotatedFunction(true), onExit());
		}
		else
		{
			TRY(_, enumFieldDeclaration(), onExit());
		}
	}

	return onExit();
}

/**
 * traitDefinition: trait templateArguments ident ":\n" indent (functionDeclaration "\n")*
 * deindent
 */
Expected<mlir::rlc::UncheckedTraitDefinition> Parser::traitDefinition()
{
	auto location = getCurrentSourcePos();
	auto pos = builder.saveInsertionPoint();
	auto onExit = [&, this]() { builder.restoreInsertionPoint(pos); };
	EXPECT(Token::KeywordTrait, onExit());
	TRY(parameters, templateArguments(), onExit());
	llvm::SmallVector<mlir::Type, 3> parameterTypes(
			parameters->begin(), parameters->end());
	auto typeRanges = templateTypeRanges;
	EXPECT(Token::Identifier, onExit());
	auto traitName = lIdent;
	auto trait = builder.create<mlir::rlc::UncheckedTraitDefinition>(
			location,
			traitName,
			builder.getTypeArrayAttr(parameterTypes));
	trait->setAttr("template_type_ranges", builder.getArrayAttr(typeRanges));
	builder.createBlock(&trait.getBody());
	builder.setInsertionPoint(
			&trait.getBody().front(), trait.getBody().front().begin());

	EXPECT(Token::Colons, onExit());
	TRY(comment, endOfLine(), onExit());
	mlir::rlc::setInlineComment(trait, *comment);
	EXPECT(Token::Indent, onExit());
	while (not accept<Token::Deindent>())
	{
		TRY(fun, functionDeclaration(), onExit());
		TRY(comment, endOfLine(), onExit());
		mlir::rlc::setInlineComment(*fun, *comment);
	}
	onExit();

	return trait;
}

llvm::Expected<mlir::rlc::TypeAliasOp> Parser::usingStatement()
{
	EXPECT(Token::KeywordUsing);
	auto location = getCurrentSourcePos();
	auto startLocation = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
	EXPECT(Token::Identifier);
	std::string name = lIdent;
	auto endLocation = mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos());

	EXPECT(Token::Equal);
	TRY(typeUse, singleTypeUse());
	return builder.create<mlir::rlc::TypeAliasOp>(
			location,
			name,
			(*typeUse).getType(),
			mlir::rlc::SourceRangeAttr::get(startLocation, endLocation),
			*typeUse);
}

llvm::Expected<mlir::rlc::ConstantGlobalOp> Parser::globalConstant()
{
	auto location = getCurrentSourcePos();
	EXPECT(Token::KeywordConst);
	EXPECT(Token::Identifier);
	std::string name = lIdent;
	EXPECT(Token::Equal);
	int mult = accept(Token::Minus) ? -1 : 1;
	if (accept<Token::Double>())
		return builder.create<mlir::rlc::ConstantGlobalOp>(
				location,
				mlir::rlc::FloatType::get(builder.getContext()),
				builder.getF64FloatAttr(lDouble * mult),
				name);

	if (accept<Token::Int64>())
		return builder.create<mlir::rlc::ConstantGlobalOp>(
				location,
				mlir::rlc::IntegerType::getInt64(builder.getContext()),
				builder.getIntegerAttr(builder.getIntegerType(64), lInt64 * mult),
				name);

	if (accept<Token::Character>())
		return builder.create<mlir::rlc::ConstantGlobalOp>(
				location,
				mlir::rlc::IntegerType::getInt8(builder.getContext()),
				builder.getIntegerAttr(builder.getIntegerType(8), lInt64 * mult),
				name);

	// const NAME = function()
	// The function is called once when the process starts and its result is
	// stored in the global. The type is deduced from the callee.
	if (mult == 1 and accept<Token::Identifier>())
	{
		std::string callee = lIdent;
		EXPECT(Token::LPar);
		EXPECT(Token::RPar);
		auto global = builder.create<mlir::rlc::ConstantGlobalOp>(
				location,
				mlir::rlc::UnknownType::get(builder.getContext()),
				mlir::FlatSymbolRefAttr::get(builder.getContext(), callee),
				name);
		global->setAttr(
				mlir::rlc::ConstantGlobalOp::declarationLocAttrName, location);
		return global;
	}

	auto location2 = getCurrentSourcePos();
	return make_error<RlcError>(
			"Expected int, float, char or a call to a function without arguments",
			RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
			location2);
}

Expected<mlir::rlc::Comment> Parser::comment()
{
	auto loc = getCurrentSourcePos();
	EXPECT(Token::KeywordComment);
	if (attachComments)
		return builder.createComment(loc, lString);
	return mlir::rlc::Comment(nullptr);
}

// Each input pattern declares an independent unary compile-time overload.
// Keep source grouping for the formatter only.
Expected<mlir::Operation*> Parser::mapDeclaration()
{
	using namespace mlir::rlc;
	next();	 // contextual "map"
	auto nameStart = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
	EXPECT(Token::Identifier);
	auto name = builder.getStringAttr(lIdent);
	auto nameRange = SourceRangeAttr::get(
			nameStart, mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos()));
	// map NAME -> Trait: what the rules give must implement the trait
	mlir::StringAttr trait;
	mlir::rlc::SourceRangeAttr traitRange;
	if (accept<Token::Arrow>())
	{
		auto begin = mlir::cast<mlir::FileLineColLoc>(getCurrentSourcePos());
		TRY(written, traitName());
		trait = builder.getStringAttr(*written);
		traitRange = SourceRangeAttr::get(
				begin, mlir::cast<mlir::FileLineColLoc>(getLastTokenEndPos()));
	}
	EXPECT(Token::Colons);
	TRY(header, endOfLine());
	EXPECT(Token::Indent);
	mlir::Operation* first = nullptr;
	auto markRow = [&](mlir::Operation* op) {
		if (!op)
			return;
		op->setAttr("map_row", builder.getUnitAttr());
		if (!first)
		{
			first = op;
			first->setAttr("map_header", name);
			first->setAttr("map_name_range", nameRange);
			if (trait)
			{
				first->setAttr("map_trait", trait);
				first->setAttr("map_trait_range", traitRange);
			}
			if (*header)
			{
				first->setAttr("map_comment", header->getTextAttr());
				header->erase();
			}
		}
	};
	bool hasRule = false;
	while (current != Token::Deindent && current != Token::End)
	{
		if (accept<Token::Newline>())
			continue;
		if (current == Token::KeywordComment)
		{
			TRY(c, comment());
			markRow(*c);
			continue;
		}
		auto loc = getCurrentSourcePos();
		llvm::SmallVector<mlir::Type> parameters;
		llvm::SmallVector<mlir::Attribute, 4> typeRanges;
		if (accept<Token::KeywordFor>())
		{
			TRY(params, templateArguments());
			parameters.append(params->begin(), params->end());
			typeRanges = templateTypeRanges;
		}
		llvm::SmallVector<ShugarizedTypeAttr> patterns;
		do
		{
			TRY(pattern, singleTypeUse());
			patterns.push_back(*pattern);
		} while (accept<Token::Comma>());
		EXPECT(Token::Arrow);
		TRY(result, singleTypeUse());
		TRY(trailing, endOfLine());
		auto kind = TypeType::get(ctx);
		for (auto [index, pattern] : llvm::enumerate(patterns))
		{
			auto input = TypePatternType::get(ctx, pattern.getType());
			auto range = pattern.getLocation();
			auto arg = FunctionArgumentAttr::get(
					ctx, "$input", range, pattern.replaceType(input));
			auto info =
					FunctionInfoAttr::get(ctx, { arg }, result->replaceType(kind));
			auto fun = builder.create<CompileTimeFunctionOp>(
					loc,
					name,
					info,
					mlir::FunctionType::get(ctx, { input }, { kind }),
					false);
			if (!parameters.empty())
			{
				fun->setAttr(
						"pattern_parameters", builder.getTypeArrayAttr(parameters));
				fun->setAttr("template_type_ranges", builder.getArrayAttr(typeRanges));
			}
			if (!index)
			{
				markRow(fun);
				setInlineComment(fun, *trailing);
			}
			else
			{
				fun->setAttr("map_extra", builder.getUnitAttr());
			}
			mlir::OpBuilder::InsertionGuard guard(builder);
			builder.createBlock(&fun.getBody(), {}, { input }, { range.getStart() });
			builder.create<ReturnTypeStatement>(loc, result->getType(), *result);
			emitYieldIfNeeded(loc);
		}
		hasRule = true;
	}
	if (!hasRule)
		return make_error<RlcError>(
				"expected a mapping rule",
				RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
				getCurrentSourcePos());
	EXPECT(Token::Deindent);
	return first;
}

Expected<mlir::ModuleOp> Parser::system(mlir::ModuleOp destination)
{
	auto location = getCurrentSourcePos();
	std::string name = "unknown";
	if (accept<Token::KeywordSystem>())
	{
		EXPECT(Token::Identifier);
		name = lIdent;
		TRY(comment, endOfLine());
	}

	auto module = destination == nullptr
										? mlir::ModuleOp::create(location, llvm::StringRef(name))
										: destination;
	builder.setInsertionPointToStart(
			&*module.getBodyRegion().getBlocks().begin());

	while (current != Token::End)
	{
		while (acceptEndOfLine() or accept<Token::Indent>() or
					 accept<Token::Deindent>())
			;

		if (current == Token::KeywordComment)
		{
			TRY(c, comment());
			continue;
		}

		if (current == Token::End)
		{
			continue;
		}

		if (current == Token::Identifier && lexer.lastIndent() == "map")
		{
			TRY(f, mapDeclaration());
			continue;
		}

		if (current == Token::KeywordExtern)
		{
			TRY(f, externFunctionDeclaration());
			continue;
		}

		bool emitClasses = false;
		if (accept(Token::AnnotationIntroducer))
		{
			if (current != Token::KeywordActionClass)
			{
				TRY(f, annotatedFunction());
				continue;
			}
			EXPECT(Token::KeywordActionClass);
			TRY(comment, endOfLine());
			emitClasses = true;
		}
		if (current == Token::KeywordAction)
		{
			TRY(f, topLevelAction(emitClasses));
			continue;
		}

		if (current == Token::KeywordConst)
		{
			TRY(f, globalConstant());
			if (current == Token::KeywordComment)
			{
				TRY(c, comment());
				mlir::rlc::setInlineComment(*f, *c);
			}
			continue;
		}

		if (current == Token::KeywordFun or current == Token::KeywordGen)
		{
			TRY(f, functionDefinition());
			continue;
		}

		if (current == Token::KeywordEnum)
		{
			TRY(f, enumDeclaration());
			continue;
		}

		if (current == Token::KeywordClass)
		{
			TRY(f, classDeclaration());
			continue;
		}

		if (current == Token::KeywordUsing)
		{
			TRY(f, usingStatement());
			if (current == Token::KeywordComment)
			{
				TRY(c, comment());
				mlir::rlc::setInlineComment(*f, *c);
			}
			continue;
		}

		if (accept<Token::KeywordImport>())
		{
			auto loc = getCurrentSourcePos();
			EXPECT(Token::Identifier);

			std::string subFileAsWritten = lIdent;
			std::string subFile = lIdent;
			while (accept<Token::Dot>())
			{
				subFile.append("/");
				subFileAsWritten.append(".");
				EXPECT(Token::Identifier);
				subFile.append(lIdent);
				subFileAsWritten.append(lIdent);
			}
			TRY(comment, endOfLine());
			importedFiles.push_back(subFile + ".rl");
			auto op = builder.createImport(loc, subFileAsWritten);
			mlir::rlc::setInlineComment(op, *comment);
			continue;
		}

		if (current == Token::KeywordTrait)
		{
			TRY(f, traitDefinition());
			continue;
		}
		auto location = getCurrentSourcePos();
		return make_error<RlcError>(
				"Expected declaration of function, action, class, constant or alias ",
				RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
				location);
	}
	return module;
}
