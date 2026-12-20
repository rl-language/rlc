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

// Parsing of format strings, see docs/format_strings_design.md.
//
// The lexer hands over the lines between the opening and the closing """.
// This file applies the margin, splits the lines into text, inserted values
// and block directives, and emits the body of a rlc.format_string operation:
// the declaration of the string being built, one statement for each piece of
// text or inserted value, ifs and fors for the blocks, and a yield of the
// string.

#include "llvm/ADT/StringExtras.h"
#include "rlc/parser/Parser.hpp"
#include "rlc/utils/Error.hpp"

using namespace rlc;

namespace rlc
{
	class FormatStringParser
	{
		public:
		FormatStringParser(
				Parser& parser,
				const FormatStringToken& token,
				mlir::Location location,
				std::string outName)
				: parser(parser),
					builder(parser.builder),
					token(token),
					leader(token.leader),
					location(location),
					outName(std::move(outName))
		{
		}

		// checks the margin and fills lines and raw
		llvm::Error applyMargin();
		// emits the statements of the body at the current insertion point
		llvm::Error emitBody();

		const std::string& getRaw() const { return raw; }

		private:
		enum class Kind
		{
			text,
			ifDirective,
			elseIfDirective,
			elseDirective,
			forDirective,
			endDirective
		};

		struct Line
		{
			std::string text;
			size_t line;
			// column of text[0] in the source
			size_t column;
			size_t indent;
			bool blank;
		};

		struct Directive
		{
			Kind kind = Kind::text;
			// what follows the keyword, without the final ':'
			std::string payload;
			size_t payloadColumn = 0;
		};

		llvm::Error error(llvm::Twine message, size_t line, size_t column)
		{
			return llvm::make_error<RlcError>(
					message.str(),
					RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
					parser.sourceLocation(line, column));
		}

		mlir::Location loc(size_t line, size_t column)
		{
			return parser.sourceLocation(line, column);
		}

		llvm::Expected<Directive> classify(const Line& line);
		llvm::Error emitLines(
				size_t& index, size_t minIndent, size_t strip, bool top);
		llvm::Error emitIf(size_t& index, size_t strip);
		llvm::Error emitFor(size_t& index, size_t strip);
		llvm::Error emitForField(
				size_t& index,
				size_t strip,
				llvm::ArrayRef<std::string> names,
				llvm::StringRef rest,
				size_t restColumn);
		// the body of a block directive up to its end, which it consumes
		llvm::Error emitBlockUntilEnd(
				size_t& index, size_t strip, llvm::StringRef directiveName);
		llvm::Error emitBlockBody(
				size_t& index,
				size_t directiveIndent,
				size_t strip,
				llvm::StringRef directiveName,
				size_t directiveLine);
		llvm::Error emitTextLine(llvm::StringRef text, size_t line, size_t column);
		llvm::Error emitInsertion(llvm::StringRef text, size_t line, size_t column);
		void flushText();
		void emitCall(
				mlir::Location location,
				llvm::StringRef function,
				llvm::function_ref<llvm::Expected<mlir::Value>()> makeArgument);
		llvm::Error emitCallChecked(
				mlir::Location location,
				llvm::StringRef function,
				llvm::function_ref<llvm::Expected<mlir::Value>()> makeArgument);

		Parser& parser;
		mlir::rlc::IRBuilder& builder;
		const FormatStringToken& token;
		char leader;
		mlir::Location location;
		std::string outName;
		std::vector<Line> lines;
		std::string raw;
		std::string pending;
		mlir::Location pendingLocation = location;
	};
}	 // namespace rlc

llvm::Error FormatStringParser::applyMargin()
{
	const auto& margin = token.margin;
	// the character used to indent, the first one seen
	char indentChar = '\0';
	auto checkIndentation = [&](llvm::StringRef indentation,
															size_t line) -> llvm::Error {
		for (size_t i = 0; i != indentation.size(); i++)
		{
			if (indentChar == '\0')
				indentChar = indentation[i];
			if (indentation[i] != indentChar)
				return error(
						"format string mixes tabs and spaces in its indentation",
						line,
						i + 1);
		}
		return llvm::Error::success();
	};

	size_t closingLine = token.firstLine + token.lines.size();
	if (auto e = checkIndentation(margin, closingLine))
		return e;

	for (size_t i = 0; i != token.lines.size(); i++)
	{
		const auto& text = token.lines[i];
		size_t lineNumber = token.firstLine + i;
		if (text.empty())
		{
			lines.push_back(Line{ "", lineNumber, margin.size() + 1, 0, true });
			continue;
		}

		size_t indent = 0;
		while (indent < text.size() and
					 (text[indent] == ' ' or text[indent] == '\t'))
			indent++;

		if (indent == text.size())
			return error(
					"a blank line of a format string must be empty, without spaces or "
					"tabs",
					lineNumber,
					1);

		if (auto e = checkIndentation(
						llvm::StringRef(text).take_front(indent), lineNumber))
			return e;

		if (indent < margin.size())
			return error(
					"this line is indented less than the closing \"\"\" of its format "
					"string",
					lineNumber,
					indent + 1);

		auto withoutMargin = text.substr(margin.size());
		lines.push_back(Line{ withoutMargin,
													lineNumber,
													margin.size() + 1,
													indent - margin.size(),
													false });
	}

	// every line ends with a newline, so that a string made of one blank line
	// differs from an empty one
	for (const auto& line : lines)
		raw += line.text + "\n";
	return llvm::Error::success();
}

llvm::Expected<FormatStringParser::Directive> FormatStringParser::classify(
		const Line& line)
{
	Directive directive;
	if (line.blank)
		return directive;

	llvm::StringRef text = llvm::StringRef(line.text).drop_front(line.indent);
	if (text.size() < 2 or text[0] != leader)
		return directive;

	llvm::StringRef rest = text.drop_front(1);
	size_t keywordColumn = line.column + line.indent + 1;

	auto withPayload = [&](Kind kind,
												 size_t keywordSize) -> llvm::Expected<Directive> {
		llvm::StringRef payload = rest.drop_front(keywordSize);
		size_t skipped = payload.size() - payload.ltrim().size();
		payload = payload.trim();
		if (not payload.ends_with(":"))
			return error(
					"missing ':' at the end of " + llvm::Twine(leader) +
							rest.take_front(keywordSize).rtrim(),
					line.line,
					keywordColumn - 1);
		directive.kind = kind;
		directive.payload = payload.drop_back(1).rtrim().str();
		directive.payloadColumn = keywordColumn + keywordSize + skipped;
		if (directive.payload.empty())
			return error(
					"missing expression after " + llvm::Twine(leader) +
							rest.take_front(keywordSize).rtrim(),
					line.line,
					keywordColumn - 1);
		return directive;
	};

	if (rest.starts_with("if "))
		return withPayload(Kind::ifDirective, 3);
	if (rest.starts_with("else if "))
		return withPayload(Kind::elseIfDirective, 8);
	if (rest.starts_with("for "))
		return withPayload(Kind::forDirective, 4);
	if (rest.rtrim() == "else:")
	{
		directive.kind = Kind::elseDirective;
		return directive;
	}
	if (rest.rtrim() == "end")
	{
		directive.kind = Kind::endDirective;
		return directive;
	}
	return directive;
}

void FormatStringParser::emitCall(
		mlir::Location location,
		llvm::StringRef function,
		llvm::function_ref<llvm::Expected<mlir::Value>()> makeArgument)
{
	llvm::cantFail(emitCallChecked(location, function, makeArgument));
}

llvm::Error FormatStringParser::emitCallChecked(
		mlir::Location location,
		llvm::StringRef function,
		llvm::function_ref<llvm::Expected<mlir::Value>()> makeArgument)
{
	auto statement = builder.create<mlir::rlc::ExpressionStatement>(location);
	auto insertionPoint = builder.saveInsertionPoint();
	builder.createBlock(&statement.getBody());

	llvm::SmallVector<mlir::Value, 2> arguments;
	auto argument = makeArgument();
	if (!argument)
	{
		builder.create<mlir::rlc::Yield>(location);
		builder.restoreInsertionPoint(insertionPoint);
		return argument.takeError();
	}
	// a null argument means that the function takes only the string
	if (*argument)
		arguments.push_back(*argument);
	arguments.push_back(
			builder.create<mlir::rlc::UnresolvedReference>(location, outName));
	auto callee =
			builder.create<mlir::rlc::UnresolvedReference>(location, function);
	builder.create<mlir::rlc::CallOp>(
			location,
			mlir::rlc::UnknownType::get(builder.getContext()),
			callee,
			false,
			mlir::ValueRange(arguments));
	builder.create<mlir::rlc::Yield>(location);
	builder.restoreInsertionPoint(insertionPoint);
	return llvm::Error::success();
}

void FormatStringParser::flushText()
{
	if (pending.empty())
		return;
	auto text = pending;
	pending.clear();
	emitCall(
			pendingLocation,
			"append_to_string",
			[&]() -> llvm::Expected<mlir::Value> {
				return builder.create<mlir::rlc::StringLiteralOp>(
						pendingLocation, text);
			});
}

llvm::Error FormatStringParser::emitInsertion(
		llvm::StringRef text, size_t line, size_t column)
{
	flushText();
	return emitCallChecked(
			loc(line, column),
			"insert_formatted",
			[&]() -> llvm::Expected<mlir::Value> {
				return parser.parseEmbeddedExpression(text, line, column);
			});
}

llvm::Error FormatStringParser::emitTextLine(
		llvm::StringRef text, size_t line, size_t column)
{
	if (pending.empty())
		pendingLocation = loc(line, column);

	size_t i = 0;
	while (i < text.size())
	{
		char c = text[i];
		if (c != leader)
		{
			pending += c;
			i++;
			continue;
		}

		if (i + 1 < text.size() and text[i + 1] == leader)
		{
			pending += leader;
			i += 2;
			continue;
		}

		if (i + 1 < text.size() and text[i + 1] == '"')
		{
			pending += '"';
			i += 2;
			continue;
		}

		// an inserted value, find the closing leader skipping literals
		size_t end = i + 1;
		bool closed = false;
		while (end < text.size())
		{
			char current = text[end];
			if (current == '"' or current == '\'')
			{
				end++;
				while (end < text.size() and text[end] != current)
				{
					if (text[end] == '\\')
						end++;
					end++;
				}
				if (end >= text.size())
					return error(
							"unterminated literal in the value inserted here",
							line,
							column + i);
				end++;
				continue;
			}
			if (current == leader)
			{
				closed = true;
				break;
			}
			end++;
		}

		if (not closed)
			return error(
					"the value inserted here is not closed by " + llvm::Twine(leader),
					line,
					column + i);

		llvm::StringRef expression = text.slice(i + 1, end);
		size_t skipped = expression.size() - expression.ltrim().size();
		expression = expression.trim();
		if (expression.empty())
			return error("empty value inserted in a format string", line, column + i);

		if (auto e = emitInsertion(expression, line, column + i + 1 + skipped))
			return e;
		i = end + 1;
		pendingLocation = loc(line, column + i);
	}
	pending += "\n";
	return llvm::Error::success();
}

static llvm::StringRef directiveName(bool isElseIf)
{
	return isElseIf ? "else if" : "if";
}

llvm::Error FormatStringParser::emitBlockBody(
		size_t& index,
		size_t directiveIndent,
		size_t strip,
		llvm::StringRef directiveName,
		size_t directiveLine)
{
	// the first non blank line sets the indentation of the body
	size_t bodyIndent = directiveIndent;
	for (size_t j = index; j != lines.size(); j++)
	{
		if (lines[j].blank)
			continue;
		auto kind = classify(lines[j]);
		if (!kind)
			return kind.takeError();
		if (kind->kind == Kind::elseDirective or
				kind->kind == Kind::elseIfDirective or kind->kind == Kind::endDirective)
			break;
		bodyIndent = lines[j].indent;
		if (bodyIndent < directiveIndent)
			return error(
					"the body of " + llvm::Twine(leader) + directiveName +
							" is indented less than the directive",
					lines[j].line,
					lines[j].column + bodyIndent);
		break;
	}

	if (auto e = emitLines(
					index, bodyIndent, strip + (bodyIndent - directiveIndent), false))
		return e;
	flushText();

	if (index == lines.size())
		return error(
				"missing " + llvm::Twine(leader) + "end for this " +
						llvm::Twine(leader) + directiveName,
				directiveLine,
				lines.empty() ? 1 : lines[0].column + directiveIndent);

	if (lines[index].indent != directiveIndent)
		return error(
				"this directive must be at the same column as the " +
						llvm::Twine(leader) + directiveName + " it closes",
				lines[index].line,
				lines[index].column + lines[index].indent);
	return llvm::Error::success();
}

llvm::Error FormatStringParser::emitIf(size_t& index, size_t strip)
{
	const auto& line = lines[index];
	auto directive = classify(line);
	if (!directive)
		return directive.takeError();
	bool isElseIf = directive->kind == Kind::elseIfDirective;
	auto name = directiveName(isElseIf);
	auto location = loc(line.line, line.column + line.indent);

	auto ifStatement = builder.create<mlir::rlc::IfStatement>(location);
	auto insertionPoint = builder.saveInsertionPoint();
	auto* condition = builder.createBlock(&ifStatement.getCondition());
	auto* trueBranch = builder.createBlock(&ifStatement.getTrueBranch());
	auto* elseBranch = builder.createBlock(&ifStatement.getElseBranch());
	auto finish = [&]() {
		builder.setInsertionPointToEnd(condition);
		if (condition->empty() or
				not condition->back().hasTrait<mlir::OpTrait::IsTerminator>())
		{
			mlir::Value value = condition->empty()
															? mlir::Value(builder.create<mlir::rlc::Constant>(
																		location, false))
															: condition->back().getResult(0);
			builder.create<mlir::rlc::Yield>(location, mlir::ValueRange(value));
		}
		builder.setInsertionPointToEnd(trueBranch);
		parser.emitYieldIfNeeded(location);
		builder.setInsertionPointToEnd(elseBranch);
		parser.emitYieldIfNeeded(location);
		builder.restoreInsertionPoint(insertionPoint);
	};

	builder.setInsertionPointToStart(condition);
	auto condExpression = parser.parseEmbeddedExpression(
			directive->payload, line.line, directive->payloadColumn);
	if (!condExpression)
	{
		finish();
		return condExpression.takeError();
	}
	builder.create<mlir::rlc::Yield>(location, mlir::ValueRange(*condExpression));

	size_t directiveIndent = line.indent;
	size_t directiveLine = line.line;
	builder.setInsertionPointToStart(trueBranch);
	index++;
	if (auto e =
					emitBlockBody(index, directiveIndent, strip, name, directiveLine))
	{
		finish();
		return e;
	}

	auto closing = classify(lines[index]);
	if (!closing)
	{
		finish();
		return closing.takeError();
	}

	builder.setInsertionPointToStart(elseBranch);
	if (closing->kind == Kind::elseIfDirective)
	{
		// the nested if consumes the final end
		auto e = emitIf(index, strip);
		finish();
		return e;
	}

	if (closing->kind == Kind::elseDirective)
	{
		size_t elseLine = lines[index].line;
		index++;
		if (auto e = emitBlockBody(index, directiveIndent, strip, "else", elseLine))
		{
			finish();
			return e;
		}
		auto end = classify(lines[index]);
		if (!end)
		{
			finish();
			return end.takeError();
		}
		if (end->kind != Kind::endDirective)
		{
			finish();
			return error(
					"expected " + llvm::Twine(leader) + "end after the body of " +
							llvm::Twine(leader) + "else",
					lines[index].line,
					lines[index].column + lines[index].indent);
		}
	}

	if (closing->kind == Kind::forDirective)
	{
		finish();
		return error("unexpected directive", lines[index].line, 1);
	}

	index++;
	finish();
	return llvm::Error::success();
}

static bool isIdentifierStart(char c) { return isalpha(c) != 0 or c == '_'; }
static bool isIdentifierChar(char c) { return isalnum(c) != 0 or c == '_'; }

llvm::Error FormatStringParser::emitFor(size_t& index, size_t strip)
{
	const auto& line = lines[index];
	auto directive = classify(line);
	if (!directive)
		return directive.takeError();
	auto location = loc(line.line, line.column + line.indent);

	llvm::StringRef payload = directive->payload;
	size_t nameEnd = 0;
	if (payload.empty() or not isIdentifierStart(payload[0]))
		return error(
				"expected the name of the loop variable after " + llvm::Twine(leader) +
						"for",
				line.line,
				directive->payloadColumn);
	while (nameEnd < payload.size() and isIdentifierChar(payload[nameEnd]))
		nameEnd++;
	auto varName = payload.take_front(nameEnd).str();
	llvm::StringRef rest = payload.drop_front(nameEnd);
	size_t restColumn = directive->payloadColumn + nameEnd;
	auto skipBlanks = [&]() {
		size_t skipped = rest.size() - rest.ltrim().size();
		rest = rest.ltrim();
		restColumn += skipped;
	};
	skipBlanks();

	// for name, field of value: iterates over fields, as the statement does
	std::vector<std::string> names{ varName };
	while (rest.starts_with(","))
	{
		rest = rest.drop_front(1);
		restColumn += 1;
		skipBlanks();
		size_t end = 0;
		while (end < rest.size() and isIdentifierChar(rest[end]))
			end++;
		auto name = rest.take_front(end);
		if (rest.empty() or not isIdentifierStart(rest[0]) or name == "of" or
				name == "in")
			return error(
					"expected the name of a loop variable after ','",
					line.line,
					restColumn);
		names.push_back(name.str());
		rest = rest.drop_front(end);
		restColumn += end;
		skipBlanks();
	}
	if (rest.starts_with("of ") or rest.starts_with("of\t"))
	{
		rest = rest.drop_front(2);
		restColumn += 2;
		skipBlanks();
		return emitForField(index, strip, names, rest, restColumn);
	}
	if (names.size() != 1)
		return error(
				"expected 'of' after the loop variables, only loops over fields "
				"declare more than one",
				line.line,
				restColumn);
	if (not rest.starts_with("in ") and not rest.starts_with("in\t"))
		return error(
				"expected 'in' or 'of' after the loop variable", line.line, restColumn);
	size_t skipped = 0;
	rest = rest.drop_front(2);
	restColumn += 2;
	skipped = rest.size() - rest.ltrim().size();
	rest = rest.ltrim();
	restColumn += skipped;

	auto forLoop = builder.createForLoopStatement(location);
	auto insertionPoint = builder.saveInsertionPoint();
	auto* range = builder.createBlock(&forLoop.getRangeExpression());
	auto* body = builder.createBlock(&forLoop.getBody());
	auto finish = [&]() {
		builder.setInsertionPointToEnd(range);
		if (range->empty() or
				not range->back().hasTrait<mlir::OpTrait::IsTerminator>())
		{
			mlir::Value value = range->empty()
															? mlir::Value(builder.create<mlir::rlc::Constant>(
																		location, false))
															: range->back().getResult(0);
			builder.create<mlir::rlc::Yield>(location, mlir::ValueRange(value));
		}
		builder.setInsertionPointToEnd(body);
		parser.emitYieldIfNeeded(location);
		builder.restoreInsertionPoint(insertionPoint);
	};

	builder.setInsertionPointToStart(range);
	auto list = parser.parseEmbeddedExpression(rest, line.line, restColumn);
	if (!list)
	{
		finish();
		return list.takeError();
	}
	builder.create<mlir::rlc::Yield>(location, mlir::ValueRange(*list));

	builder.setInsertionPointToStart(body);
	builder.createForLoopVarDeclOp(
			location, mlir::rlc::UnknownType::get(builder.getContext()), varName);

	auto e = emitBlockUntilEnd(index, strip, "for");
	finish();
	return e;
}

llvm::Error FormatStringParser::emitBlockUntilEnd(
		size_t& index, size_t strip, llvm::StringRef directiveName)
{
	size_t directiveIndent = lines[index].indent;
	size_t directiveLine = lines[index].line;
	index++;
	if (auto e = emitBlockBody(
					index, directiveIndent, strip, directiveName, directiveLine))
		return e;

	auto closing = classify(lines[index]);
	if (!closing)
		return closing.takeError();
	if (closing->kind != Kind::endDirective)
		return error(
				"expected " + llvm::Twine(leader) + "end after the body of " +
						llvm::Twine(leader) + directiveName,
				lines[index].line,
				lines[index].column + lines[index].indent);
	index++;
	return llvm::Error::success();
}

llvm::Error FormatStringParser::emitForField(
		size_t& index,
		size_t strip,
		llvm::ArrayRef<std::string> names,
		llvm::StringRef rest,
		size_t restColumn)
{
	const auto& line = lines[index];
	auto location = loc(line.line, line.column + line.indent);

	llvm::SmallVector<llvm::StringRef, 2> nameRefs(names.begin(), names.end());
	auto statement = builder.create<mlir::rlc::ForFieldStatement>(
			location, builder.getStrArrayAttr(nameRefs));
	auto insertionPoint = builder.saveInsertionPoint();

	// each loop variable has its own type in each iteration, as in the
	// statement written outside of format strings
	llvm::SmallVector<mlir::Type, 2> types;
	llvm::SmallVector<mlir::Location, 2> locations;
	for (size_t i = 0; i != names.size(); i++)
	{
		types.push_back(mlir::rlc::TemplateParameterType::get(
				builder.getContext(),
				("implicit_template_" +
				 llvm::Twine(parser.currentTemplateTypeIndex++))
						.str(),
				nullptr,
				mlir::Type()));
		locations.push_back(location);
	}
	auto* body = builder.createBlock(
			&statement.getBody(), statement.getBody().end(), types, locations);
	auto* condition = builder.createBlock(&statement.getCondition());

	llvm::SmallVector<mlir::Value, 2> values;
	auto finish = [&]() {
		builder.setInsertionPointToEnd(condition);
		builder.create<mlir::rlc::Yield>(location, values);
		builder.setInsertionPointToEnd(body);
		parser.emitYieldIfNeeded(location);
		builder.restoreInsertionPoint(insertionPoint);
	};

	builder.setInsertionPointToStart(condition);
	auto iterated = parser.parseEmbeddedExpressions(rest, line.line, restColumn);
	if (!iterated)
	{
		finish();
		return iterated.takeError();
	}
	values = *iterated;

	builder.setInsertionPointToStart(body);
	auto e = emitBlockUntilEnd(index, strip, "for");
	finish();
	return e;
}

llvm::Error FormatStringParser::emitLines(
		size_t& index, size_t minIndent, size_t strip, bool top)
{
	while (index < lines.size())
	{
		const auto& line = lines[index];
		if (line.blank)
		{
			if (pending.empty())
				pendingLocation = loc(line.line, line.column);
			pending += "\n";
			index++;
			continue;
		}

		auto directive = classify(line);
		if (!directive)
			return directive.takeError();

		auto kind = directive->kind;
		if (kind == Kind::elseDirective or kind == Kind::elseIfDirective or
				kind == Kind::endDirective)
		{
			if (top)
				return error(
						"this directive closes no " + llvm::Twine(leader) + "if or " +
								llvm::Twine(leader) + "for",
						line.line,
						line.column + line.indent);
			return llvm::Error::success();
		}

		if (line.indent < minIndent)
			return error(
					"this line is indented less than the first line of its block",
					line.line,
					line.column + line.indent);

		if (kind == Kind::ifDirective)
		{
			flushText();
			if (auto e = emitIf(index, strip))
				return e;
			continue;
		}

		if (kind == Kind::forDirective)
		{
			flushText();
			if (auto e = emitFor(index, strip))
				return e;
			continue;
		}

		if (auto e = emitTextLine(
						llvm::StringRef(line.text).drop_front(strip),
						line.line,
						line.column + strip))
			return e;
		index++;
	}
	return llvm::Error::success();
}

llvm::Error FormatStringParser::emitBody()
{
	size_t index = 0;
	if (auto e = emitLines(index, 0, 0, true))
		return e;

	// the trailing newline: when the string ends with text it is dropped here,
	// when it ends with a block the string drops it once it is built
	if (not pending.empty())
	{
		if (pending.back() == '\n')
			pending.pop_back();
		flushText();
	}
	else if (not lines.empty())
	{
		emitCall(
				location,
				"drop_trailing_newline",
				[&]() -> llvm::Expected<mlir::Value> { return mlir::Value(); });
	}
	return llvm::Error::success();
}

llvm::Expected<mlir::Value> Parser::parseEmbeddedExpression(
		llvm::StringRef text, size_t line, size_t column)
{
	Parser nested(ctx, text.str(), fileName, false, line - 1, column - 1);
	nested.builder.setInsertionPoint(
			builder.getInsertionBlock(), builder.getInsertionPoint());
	auto result = nested.expression();
	if (!result)
		return result.takeError();
	while (nested.accept<Token::Newline>())
		;
	if (nested.current != Token::End)
		return llvm::make_error<RlcError>(
				"unexpected text after the inserted expression",
				RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
				nested.getCurrentSourcePos());
	return result;
}

llvm::Expected<llvm::SmallVector<mlir::Value, 2>>
Parser::parseEmbeddedExpressions(llvm::StringRef text, size_t line, size_t column)
{
	Parser nested(ctx, text.str(), fileName, false, line - 1, column - 1);
	nested.builder.setInsertionPoint(
			builder.getInsertionBlock(), builder.getInsertionPoint());
	llvm::SmallVector<mlir::Value, 2> values;
	do
	{
		auto result = nested.expression();
		if (!result)
			return result.takeError();
		values.push_back(*result);
	} while (nested.accept<Token::Comma>());
	while (nested.accept<Token::Newline>())
		;
	if (nested.current != Token::End)
		return llvm::make_error<RlcError>(
				"unexpected text after the iterated expressions",
				RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
				nested.getCurrentSourcePos());
	return values;
}

llvm::Expected<mlir::rlc::ShugarizedTypeAttr> Parser::parseEmbeddedType(
		llvm::StringRef text, size_t line, size_t column)
{
	Parser nested(ctx, text.str(), fileName, false, line - 1, column - 1);
	return nested.singleTypeUse();
}

llvm::Expected<mlir::Value> Parser::formatStringExpression()
{
	auto location = getCurrentSourcePos();
	if (auto e = expect(Token::FormatString); !e)
		return e.takeError();

	const auto token = lFormatString;
	if (not token.error.empty())
		return llvm::make_error<RlcError>(
				token.error,
				RlcErrorCategory::errorCode(RlcErrorCode::unexpectedToken),
				sourceLocation(token.errorLine, token.errorColumn));

	std::string outName = "$format_" + std::to_string(formatStringCounter++);
	FormatStringParser formatParser(*this, token, location, outName);
	if (auto e = formatParser.applyMargin())
		return std::move(e);

	auto op = builder.create<mlir::rlc::FormatStringOp>(
			location, unkType(), formatParser.getRaw(), std::string(1, token.leader));
	auto insertionPoint = builder.saveInsertionPoint();
	builder.createBlock(&op.getBody());

	// the string being built
	auto declaration = builder.create<mlir::rlc::DeclarationStatement>(
			location, unkType(), outName);
	{
		auto declarationPoint = builder.saveInsertionPoint();
		builder.createBlock(&declaration.getBody());
		auto stringType = parseEmbeddedType("String", 1, 1);
		if (!stringType)
		{
			builder.restoreInsertionPoint(insertionPoint);
			return stringType.takeError();
		}
		auto construct = builder.create<mlir::rlc::ConstructOp>(
				location, stringType->getType(), *stringType);
		builder.create<mlir::rlc::Yield>(location, mlir::ValueRange({ construct }));
		builder.restoreInsertionPoint(declarationPoint);
	}

	auto onExit = [&]() {
		auto reference =
				builder.create<mlir::rlc::UnresolvedReference>(location, outName);
		builder.create<mlir::rlc::Yield>(location, mlir::ValueRange({ reference }));
		builder.restoreInsertionPoint(insertionPoint);
	};

	if (auto e = formatParser.emitBody())
	{
		onExit();
		return std::move(e);
	}
	onExit();
	return op.getResult();
}
