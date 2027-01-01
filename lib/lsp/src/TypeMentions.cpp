/*
Copyright 2026 Massimo Fioravanti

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
#include "rlc/lsp/TypeMentions.hpp"

#include "llvm/ADT/ScopeExit.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/MemoryBuffer.h"
#include "rlc/dialect/Paths.hpp"

using namespace mlir::rlc::lsp;

struct TypeMentions::Site
{
	// zero based
	llvm::lsp::Range range;
	mlir::Type type;
};

static llvm::lsp::Position toPosition(mlir::FileLineColLoc location)
{
	return llvm::lsp::Position(
			static_cast<int>(location.getLine()) - 1,
			static_cast<int>(location.getColumn()) - 1);
}

static bool isIdentifier(char c) { return llvm::isAlnum(c) or c == '_'; }
static bool startsIdentifier(char c) { return llvm::isAlpha(c) or c == '_'; }

// the type without its alias and without ref, frm and ctx
static mlir::Type strip(mlir::Type type)
{
	while (type)
	{
		if (auto alias = mlir::dyn_cast<mlir::rlc::AliasType>(type))
			type = alias.getUnderlying();
		else if (auto reference = mlir::dyn_cast<mlir::rlc::ReferenceType>(type))
			type = reference.getUnderlying();
		else if (auto frame = mlir::dyn_cast<mlir::rlc::FrameType>(type))
			type = frame.getUnderlying();
		else if (auto context = mlir::dyn_cast<mlir::rlc::ContextType>(type))
			type = context.getUnderlying();
		else
			break;
	}
	return type;
}

// Reads a type as Parser::singleTypeUse does, recording the names in it. It
// accepts anything, since the program may be incomplete.
class TypeMentions::Scanner
{
	public:
	struct Found
	{
		size_t begin;
		size_t end;
		mlir::Operation* target;
		mlir::Type result;
	};

	// written is the type the parser made of the text, or null
	Scanner(TypeMentions& owner, llvm::StringRef text, mlir::Type written)
			: owner(owner), text(text), written(written)
	{
	}

	// Returns the type, or null when it is not known. The result for a path is
	// the type of what it leads to.
	mlir::Type type()
	{
		auto first = single();
		while (skipSpace(), consume("|"))
		{
			single();
			first = nullptr;
		}
		return first;
	}

	bool atEnd() const { return i >= text.size(); }

	std::vector<Found> found;

	private:
	char peek(size_t offset = 0) const
	{
		return i + offset < text.size() ? text[i + offset] : '\0';
	}

	bool consume(llvm::StringRef token)
	{
		if (not text.drop_front(std::min(i, text.size())).starts_with(token))
			return false;
		i += token.size();
		return true;
	}

	void skipSpace()
	{
		while (not atEnd())
		{
			if (peek() == '#')
				while (not atEnd() and peek() != '\n')
					i++;
			else if (llvm::isSpace(peek()))
				i++;
			else
				break;
		}
	}

	llvm::StringRef identifier()
	{
		auto name = text.drop_front(i).take_while(isIdentifier);
		i += name.size();
		return name;
	}

	// the text between quotes
	llvm::StringRef string()
	{
		size_t begin = ++i;
		while (not atEnd() and peek() != '"')
			i += peek() == '\\' ? 2 : 1;
		auto value = text.slice(begin, i);
		i++;
		return value;
	}

	void record(
			llvm::StringRef name, mlir::Operation* target, mlir::Type result = nullptr)
	{
		size_t begin = name.data() - text.data();
		if (target)
			found.push_back({ begin, begin + name.size(), target, result });
	}

	// visits the elements up to the bracket that closes the current one
	template<typename Visit>
	void group(char close, Visit visit)
	{
		i++;
		while (skipSpace(), not atEnd() and peek() != close)
		{
			auto before = i;
			if (consume("->") or consume(","))
				continue;
			visit();
			if (i == before)
				i++;
		}
		i++;
	}
	void group(char close)
	{
		group(close, [&] { type(); });
	}

	mlir::Type stepInto(mlir::Type from, llvm::StringRef field)
	{
		record(field, owner.fieldOf(from, field));
		for (const auto& [name, type] : owner.fieldsOf(from))
			if (name == field)
				return type;
		return nullptr;
	}

	// Path<Root, "field", Index>, already read up to Path
	void explicitPath()
	{
		mlir::Type current;
		bool first = true;
		group('>', [&] {
			if (first)
				current = type();
			else if (peek() == '"')
				current = stepInto(current, string());
			else
			{
				type();
				current = owner.elementOf(current);
			}
			first = false;
		});
	}

	mlir::Type instance(llvm::StringRef name, llvm::ArrayRef<mlir::Type> arguments)
	{
		auto declared = owner.typeNamed(name);
		auto cls = mlir::dyn_cast_if_present<mlir::rlc::ClassType>(declared);
		if (not cls or llvm::is_contained(arguments, mlir::Type()))
			return declared;
		auto type = mlir::rlc::ClassType::getIdentified(
				cls.getContext(), cls.getName(), arguments);
		return type.isInitialized() ? type : cls;
	}

	mlir::Type resultOfCall(llvm::StringRef name)
	{
		mlir::Type result;
		if (written)
			written.walk([&](mlir::rlc::TypeCallType call) {
				if (not result and call.getName() == name)
					result = call.getResult();
			});
		return result;
	}

	mlir::Type nonArray()
	{
		skipSpace();
		if (peek() == '"')
			return string(), nullptr;
		if (peek() == '(')
			return group(')'), nullptr;
		if (peek() == '[')
			return group(']'), nullptr;
		if (peek() == '{')
			return group('}'), nullptr;
		if (not startsIdentifier(peek()))
		{
			// numbers, and punctuation of literals
			if (not llvm::isDigit(peek()))
				return nullptr;
			while (llvm::isAlnum(peek()) or
						 (peek() == '.' and llvm::isDigit(peek(1))))
				i++;
			return nullptr;
		}

		auto name = identifier();
		if (name == "ref" or name == "frm" or name == "ctx" or name == "type")
		{
			skipSpace();
			if (startsIdentifier(peek()))
				return nonArray();
			if (peek() == '<')
				group('>');
			return nullptr;
		}
		if (peek() == '(')
		{
			auto result = resultOfCall(name);
			record(name, owner.compileTimeFunctionNamed(name), result);
			group(')');
			return result;
		}
		record(name, owner.named(name));
		if (consume("::"))
			return identifier(), nullptr;
		if (peek() == '{')
			return group('}'), nullptr;
		if (peek() != '<')
			return owner.typeNamed(name);
		if (name == "Path")
			return explicitPath(), nullptr;
		llvm::SmallVector<mlir::Type> arguments;
		group('>', [&] {
			auto before = found.size();
			auto argument = type();
			// a path as argument is not the type it leads to
			bool isPath = llvm::any_of(
					llvm::drop_begin(found, before), [&](const Found& mention) {
						return mlir::isa<
								mlir::rlc::ClassFieldDeclaration,
								mlir::rlc::DeclarationStatement>(mention.target);
					});
			arguments.push_back(isPath ? nullptr : argument);
		});
		return instance(name, arguments);
	}

	mlir::Type single()
	{
		auto current = nonArray();
		while (true)
		{
			if (peek() == '.' and startsIdentifier(peek(1)))
			{
				i++;
				current = stepInto(current, identifier());
			}
			else if (peek() == '[')
			{
				group(']');
				current = owner.elementOf(current);
			}
			else
				return current;
		}
	}

	TypeMentions& owner;
	llvm::StringRef text;
	mlir::Type written;
	size_t i = 0;
};

TypeMentions::TypeMentions(mlir::ModuleOp module, llvm::StringRef contents)
		: module(module), contents(contents.str())
{
	auto add = [&](auto op, llvm::StringRef name) {
		names.try_emplace(name, op.getOperation());
	};
	for (auto op : module.getOps<mlir::rlc::ClassDeclaration>())
		add(op, op.getName());
	for (auto op : module.getOps<mlir::rlc::TypeAliasOp>())
		add(op, op.getName());
	for (auto op : module.getOps<mlir::rlc::TraitDefinition>())
		add(op, op.getMetaType().getName());
	for (auto op : module.getOps<mlir::rlc::FunctionOp>())
		if (not op.getIsMemberFunction())
			add(op, op.getUnmangledName());
	for (auto op : module.getOps<mlir::rlc::ConstantGlobalOp>())
		add(op, op.getName());
	for (auto op : module.getOps<mlir::rlc::CompileTimeFunctionOp>())
		compileTimeFunctions.try_emplace(op.getUnmangledName(), op);
	collectSites();
}

TypeMentions::~TypeMentions() = default;

void TypeMentions::collectSites()
{
	auto add = [&](mlir::rlc::SourceRangeAttr range, mlir::Type type) {
		if (not range or not range.getStart() or not range.getEnd())
			return;
		sites[range.getStart().getFilename()].push_back(
				{ llvm::lsp::Range(
							toPosition(range.getStart()), toPosition(range.getEnd())),
					type });
	};
	module.walk([&](mlir::Operation* op) {
		if (auto user = mlir::dyn_cast<mlir::rlc::TypeUser>(op))
			for (auto written : user.getShugarizedTypes())
				if (written)
					add(written.getLocation(), written.getType());
		add(op->getAttrOfType<mlir::rlc::SourceRangeAttr>("map_trait_range"), {});
		if (auto ranges = op->getAttrOfType<mlir::ArrayAttr>("template_type_ranges"))
			for (auto range : ranges)
				add(mlir::dyn_cast<mlir::rlc::SourceRangeAttr>(range), {});
	});
}

const std::vector<TypeMention>& TypeMentions::inFile(llvm::StringRef file)
{
	auto [entry, isNew] = mentions.try_emplace(file);
	auto& result = entry->second;
	auto here = sites.find(file);
	if (not isNew or here == sites.end())
		return result;

	std::unique_ptr<llvm::MemoryBuffer> buffer;
	llvm::StringRef text = contents;
	if (file != mlir::cast<mlir::FileLineColLoc>(module.getLoc()).getFilename())
	{
		auto loaded = llvm::MemoryBuffer::getFile(file);
		if (not loaded)
			return result;
		buffer = std::move(*loaded);
		text = buffer->getBuffer();
	}

	std::vector<size_t> lines = { 0 };
	for (size_t i = 0; i != text.size(); i++)
		if (text[i] == '\n')
			lines.push_back(i + 1);
	auto offsetOf = [&](llvm::lsp::Position position) {
		if (position.line < 0 or size_t(position.line) >= lines.size())
			return text.size();
		return std::min(
				text.size(), lines[position.line] + std::max(0, position.character));
	};
	auto positionOf = [&](size_t offset) {
		auto line = std::prev(llvm::upper_bound(lines, offset)) - lines.begin();
		return llvm::lsp::Position(line, offset - lines[line]);
	};

	// The same type can be written by more operations: the result of a rule
	// with more patterns, or the instantiations of a template.
	llvm::DenseMap<size_t, size_t> known;
	for (const auto& site : here->second)
	{
		size_t begin = offsetOf(site.range.start);
		size_t end = offsetOf(site.range.end);
		if (begin >= end)
			continue;
		Scanner scanner(*this, text.slice(begin, end), site.type);
		scanner.type();
		for (const auto& mention : scanner.found)
		{
			auto [position, isNew] =
					known.try_emplace(begin + mention.begin, result.size());
			if (isNew)
				result.push_back(
						{ file.str(),
							llvm::lsp::Range(
									positionOf(begin + mention.begin),
									positionOf(begin + mention.end)),
							mention.target,
							mention.result });
			else if (not result[position->second].result)
				result[position->second].result = mention.result;
		}
	}
	llvm::sort(result, [](const TypeMention& l, const TypeMention& r) {
		return l.range < r.range;
	});
	return result;
}

const TypeMention* TypeMentions::at(const llvm::lsp::Position& position)
{
	for (const auto& mention :
			 inFile(mlir::cast<mlir::FileLineColLoc>(module.getLoc()).getFilename()))
		if (mention.range.contains(position))
			return &mention;
	return nullptr;
}

std::vector<TypeMention> TypeMentions::of(mlir::Operation* target)
{
	std::vector<std::string> files;
	for (const auto& entry : sites)
		files.push_back(entry.first().str());
	llvm::sort(files);
	std::vector<TypeMention> result;
	for (const auto& file : files)
		for (const auto& mention : inFile(file))
			if (mention.target == target)
				result.push_back(mention);
	return result;
}

mlir::Operation* TypeMentions::named(llvm::StringRef name)
{
	return names.lookup(name);
}

mlir::Operation* TypeMentions::compileTimeFunctionNamed(llvm::StringRef name)
{
	return compileTimeFunctions.lookup(name);
}

mlir::Type TypeMentions::typeNamed(llvm::StringRef name)
{
	auto* context = module.getContext();
	if (name == "Int")
		return mlir::rlc::IntegerType::getInt64(context);
	if (name == "Byte")
		return mlir::rlc::IntegerType::getInt8(context);
	if (name == "Bool")
		return mlir::rlc::BoolType::get(context);
	if (name == "Float")
		return mlir::rlc::FloatType::get(context);
	auto* op = named(name);
	if (auto cls = mlir::dyn_cast_if_present<mlir::rlc::ClassDeclaration>(op))
		return strip(cls.getDeclaredType());
	if (auto alias = mlir::dyn_cast_if_present<mlir::rlc::TypeAliasOp>(op))
		return strip(alias.getAliased());
	return nullptr;
}

std::vector<std::pair<std::string, mlir::Type>> TypeMentions::fieldsOf(
		mlir::Type owner)
{
	std::vector<std::pair<std::string, mlir::Type>> fields;
	auto cls = mlir::dyn_cast_if_present<mlir::rlc::ClassType>(strip(owner));
	if (not cls)
		return fields;
	if (cls.isInitialized() and not cls.getMembers().empty())
	{
		for (auto field : cls.getMembers())
			fields.emplace_back(field.getName().str(), strip(field.getType()));
		return fields;
	}
	// the members are not set when the program has errors
	if (auto declaration = mlir::dyn_cast_if_present<mlir::rlc::ClassDeclaration>(
					named(cls.getName()));
			declaration and not declaration.getBody().empty())
		for (auto field : declaration.getOps<mlir::rlc::ClassFieldDeclaration>())
			fields.emplace_back(
					field.getDeclaration().getName().str(),
					strip(field.getDeclaration().getDeshugarizedType()));
	return fields;
}

mlir::Operation* TypeMentions::fieldOf(mlir::Type owner, llvm::StringRef name)
{
	auto cls = mlir::dyn_cast_if_present<mlir::rlc::ClassType>(strip(owner));
	if (not cls)
		return nullptr;
	if (auto declaration = mlir::dyn_cast_if_present<mlir::rlc::ClassDeclaration>(
					named(cls.getName()));
			declaration and not declaration.getBody().empty())
		for (auto field : declaration.getOps<mlir::rlc::ClassFieldDeclaration>())
			if (field.getDeclaration().getName() == name)
				return field;

	// what an action keeps in its frame is a field of the type it returns
	mlir::Operation* variable = nullptr;
	for (auto action : module.getOps<mlir::rlc::ActionFunction>())
		if (action.getMainActionType().getNumResults() == 1 and
				action.getMainActionType().getResult(0) == cls)
			action.walk([&](mlir::rlc::DeclarationStatement statement) {
				if (not variable and statement.getSymName() == name)
					variable = statement;
			});
	return variable;
}

mlir::Type TypeMentions::elementOf(mlir::Type owner)
{
	owner = strip(owner);
	if (not owner)
		return nullptr;
	if (auto array = mlir::dyn_cast<mlir::rlc::ArrayType>(owner))
		return strip(array.getUnderlying());
	if (not mlir::isa<mlir::rlc::ClassType>(owner))
		return nullptr;

	// the errors are for who checks the program, and not for who looks at it
	mlir::ScopedDiagnosticHandler ignore(
			module.getContext(), [](mlir::Diagnostic&) {});
	if (not builder)
		builder = std::make_unique<mlir::rlc::ModuleBuilder>(module);
	llvm::SmallVector<mlir::Type> owners;
	auto path = mlir::rlc::makePath(
			{ owner, mlir::rlc::IntegerType::getInt64(module.getContext()) });
	if (mlir::rlc::walkPath(
					path, module.getLoc(), owners, builder->getSymbolTable())
					.failed())
		return nullptr;
	return strip(owners.back());
}

std::vector<std::pair<std::string, mlir::Type>> TypeMentions::fieldsAfterPath(
		llvm::StringRef text)
{
	// a part of the name of the field may be there already
	text = text.rtrim(
			"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");
	if (not text.consume_back("."))
		return {};

	size_t begin = text.size();
	int depth = 0;
	while (begin != 0)
	{
		char c = text[begin - 1];
		if (c == '>' or c == ']' or c == ')')
			depth++;
		else if (c == '<' or c == '[' or c == '(')
		{
			if (depth == 0)
				break;
			depth--;
		}
		else if (depth == 0 and c != '.' and not isIdentifier(c))
			break;
		begin--;
	}
	Scanner scanner(*this, text.drop_front(begin), nullptr);
	auto type = scanner.type();
	return scanner.atEnd() ? fieldsOf(type)
												 : std::vector<std::pair<std::string, mlir::Type>>();
}

bool TypeMentions::addValuesOf(
		mlir::Type type, std::vector<LiteralSuggestion>& values)
{
	using Kind = LiteralSuggestion::Kind;
	type = strip(type);
	// a type that was not checked, because the program has errors
	if (auto use = mlir::dyn_cast_if_present<mlir::rlc::ScalarUseType>(type))
	{
		auto name = use.getReadType();
		if (name == "StringLiteral")
			return true;
		type = name.empty() ? mlir::Type() : typeNamed(name);
	}
	if (not type)
		return false;

	if (auto alternative = mlir::dyn_cast<mlir::rlc::AlternativeType>(type))
	{
		bool known = true;
		for (auto option : alternative.getUnderlying())
			known &= addValuesOf(option, values);
		return known;
	}
	if (mlir::isa<mlir::rlc::BoolType>(type))
	{
		values.push_back({ "true", Kind::keyword, type });
		values.push_back({ "false", Kind::keyword, type });
		return true;
	}
	auto cls = mlir::dyn_cast<mlir::rlc::ClassType>(type);
	if (not cls)
		return mlir::isa<
				mlir::rlc::IntegerType,
				mlir::rlc::FloatType,
				mlir::rlc::StringLiteralType,
				mlir::rlc::ArrayType>(type);
	for (auto declaration : module.getOps<mlir::rlc::EnumDeclarationOp>())
		if (declaration.getName() == cls.getName())
		{
			for (auto member : declaration.getBody()
														 .getOps<mlir::rlc::EnumFieldDeclarationOp>())
				values.push_back({ member.getName().str(), Kind::enumMember, type });
			return true;
		}
	values.push_back({ cls.getName().str(), Kind::type, nullptr });
	return true;
}

// The code with spaces in the place of its strings and comments, which can
// have any bracket in them.
static std::string withoutStringsAndComments(llvm::StringRef text)
{
	auto code = text.str();
	for (size_t i = 0; i < code.size(); i++)
	{
		if (code[i] == '#')
			while (i < code.size() and code[i] != '\n')
				code[i++] = ' ';
		else if (code[i] == '"')
		{
			// one that is being written may have no end, so it ends with the line
			code[i++] = ' ';
			while (i < code.size() and code[i] != '"' and code[i] != '\n')
			{
				bool escapes = code[i] == '\\';
				code[i++] = ' ';
				if (escapes and i < code.size() and code[i] != '\n')
					code[i++] = ' ';
			}
			// what is left of a string is a value
			if (i < code.size() and code[i] == '"')
				code[i] = '0';
		}
	}
	return code;
}

std::optional<std::vector<LiteralSuggestion>> TypeMentions::insideLiteral(
		llvm::StringRef text)
{
	auto code = withoutStringsAndComments(text);

	// from the cursor back to the brace that is open there
	llvm::SmallVector<size_t> commas;
	std::optional<size_t> brace;
	int depth = 0;
	for (size_t i = code.size(); i != 0 and not brace; i--)
	{
		char c = code[i - 1];
		if (c == '>' and i > 1 and code[i - 2] == '-')
			continue;
		if (c == '>' or c == ']' or c == ')' or c == '}')
			depth++;
		else if (c == '<' or c == '[' or c == '(' or c == '{')
		{
			if (depth != 0)
				depth--;
			else if (c == '{')
				brace = i - 1;
			else
				return std::nullopt;
		}
		else if (c == ',' and depth == 0)
			commas.push_back(i - 1);
	}
	if (not brace)
		return std::nullopt;

	auto before = llvm::StringRef(code).take_front(*brace).rtrim();
	auto owner = typeNamed(before.take_back(
			before.size() - (before.find_last_not_of("abcdefghijklmnopqrstuvwxyz"
																							 "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
																							 "0123456789_") +
											 1)));
	auto fields = fieldsOf(owner);
	if (fields.empty())
		return std::nullopt;

	// the name before the : of an element, and what comes after it
	auto split = [](llvm::StringRef element)
			-> std::pair<llvm::StringRef, llvm::StringRef> {
		element = element.trim();
		auto name = element.take_while(isIdentifier);
		auto rest = element.drop_front(name.size()).ltrim();
		if (name.empty() or rest.starts_with("::") or not rest.consume_front(":"))
			return { "", element };
		return { name, rest.ltrim() };
	};
	llvm::StringSet<> given;
	bool positional = false;
	size_t begin = *brace + 1;
	for (auto comma : llvm::reverse(commas))
	{
		auto name = split(llvm::StringRef(code).slice(begin, comma)).first;
		positional |= name.empty();
		given.insert(name);
		begin = comma + 1;
	}
	auto [name, value] = split(llvm::StringRef(code).drop_front(begin));
	// only the start of a name can be completed
	if (not llvm::all_of(value, isIdentifier))
		return std::nullopt;

	std::vector<LiteralSuggestion> result;
	if (name.empty() and not positional)
	{
		for (const auto& [field, type] : fields)
			if (not given.contains(field))
				result.push_back({ field, LiteralSuggestion::Kind::field, type });
		return result;
	}

	mlir::Type expected;
	if (not name.empty())
	{
		for (const auto& [field, type] : fields)
			if (field == name)
				expected = type;
	}
	else if (commas.size() < fields.size())
		expected = fields[commas.size()].second;
	if (not addValuesOf(expected, result))
		return std::nullopt;
	return result;
}
