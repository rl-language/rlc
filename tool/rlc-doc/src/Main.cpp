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

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "llvm/ADT/SetOperations.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/ToolOutputFile.h"
#include "mlir/IR/BuiltinDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/Pass/PassManager.h"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/SymbolTable.h"
#include "rlc/parser/MultiFileParser.hpp"
#include "rlc/parser/Parser.hpp"
#include "rlc/utils/IRange.hpp"

using namespace llvm;

static llvm::cl::OptionCategory Category("rlc-option options");

static cl::opt<std::string> InputFilePath(
		cl::Positional, cl::desc("<input-file>"), cl::init("-"), cl::cat(Category));

static cl::opt<bool> createDirectories(
		"create-dirs",
		cl::desc("create the non existing directories to the output files"),
		cl::init(false),
		cl::cat(Category));

static cl::opt<std::string> OutputFilePath(
		"o", cl::desc("<output-file>"), cl::init("-"), cl::cat(Category));

static cl::opt<std::string> ModuleName(
		"module-name",
		cl::desc(
				"name used to import the file, as collections.vector. By default "
				"it is the name of the file"),
		cl::init(""),
		cl::cat(Category));

static cl::opt<std::string> SourceUrl(
		"source-url",
		cl::desc("address of the source of the file, which the page links"),
		cl::init(""),
		cl::cat(Category));

static cl::opt<std::string> LibraryPath(
		"library",
		cl::desc(
				"directory of a library. Writes a page for each of its modules in the "
				"directory given to -o, where types are linked to their page and to "
				"the traits they satisfy, and modules.md, which lists the modules. "
				"--source-url is then the address of the directory"),
		cl::init(""),
		cl::cat(Category));

static cl::list<std::string> EntryModules(
		"entry-module",
		cl::desc(
				"module of the library that needs declarations of the program it is "
				"compiled with. It has a page, but it is not type checked"),
		cl::cat(Category));

static cl::opt<bool> Undocumented(
		"undocumented",
		cl::desc(
				"instead of a page, list the public declarations that have no "
				"comment"),
		cl::init(false),
		cl::cat(Category));

using Lines = llvm::SmallVector<llvm::StringRef>;

static bool isBlank(llvm::StringRef line) { return line.trim().empty(); }

static bool isComment(llvm::StringRef line)
{
	return line.ltrim().starts_with("#");
}

static size_t indentation(llvm::StringRef line)
{
	return line.size() - line.ltrim().size();
}

// The text of a section comment, as "# ---- colors", or an empty string.
static llvm::StringRef sectionTitle(llvm::StringRef line)
{
	if (not line.consume_front("# ---"))
		return "";
	return line.ltrim('-').trim();
}

// The text of comment lines, without the # they start with. License headers
// are not documentation.
static std::vector<std::string> commentText(llvm::ArrayRef<llvm::StringRef> in)
{
	std::vector<std::string> out;
	for (auto line : in)
	{
		auto text = line.ltrim().ltrim('#').rtrim();
		if (text.contains("Copyright ") or text.contains("SPDX-License"))
			return {};
		text.consume_front(" ");
		out.push_back(text.str());
	}
	while (not out.empty() and isBlank(out.back()))
		out.pop_back();
	while (not out.empty() and isBlank(out.front()))
		out.erase(out.begin());
	return out;
}

// Escapes what markdown would not show as it is written, outside of `code`.
static std::string escapeProse(llvm::StringRef line)
{
	std::string out;
	bool inCode = false;
	for (size_t i = 0; i < line.size(); i++)
	{
		// Keep Markdown images in the prose of a library example.
		if (not inCode and line.drop_front(i).starts_with("!["))
		{
			auto link = line.find("](", i + 2);
			if (link != llvm::StringRef::npos)
			{
				auto end = line.find(')', link + 2);
				if (end != llvm::StringRef::npos)
				{
					out += line.slice(i, end + 1).str();
					i = end;
					continue;
				}
			}
		}
		char c = line[i];
		if (c == '`')
			inCode = not inCode;
		bool startsWord = i == 0 or not llvm::isAlnum(line[i - 1]);
		if (not inCode and
				(llvm::StringRef("<*[]\\").contains(c) or (c == '_' and startsWord) or
				 (i == 0 and (c == '>' or c == '#'))))
			out += '\\';
		out += c;
	}
	return out;
}

// Comments are paragraphs of text. What is indented by four spaces or more is
// an example.
static void printProse(std::vector<std::string> text, llvm::raw_ostream &OS)
{
	for (size_t i = 0; i < text.size(); i++)
	{
		if (isBlank(text[i]) or indentation(text[i]) != 0)
			continue;
		// A sentence that starts with a name keeps it as it is.
		auto word = llvm::StringRef(text[i]).split(' ').first;
		if ((i == 0 or isBlank(text[i - 1])) and llvm::all_of(word, llvm::isLower))
			text[i][0] = llvm::toUpper(text[i][0]);
		char last = text[i].back();
		if ((i + 1 == text.size() or isBlank(text[i + 1])) and
				(llvm::isAlnum(last) or last == '`' or last == ')'))
			text[i] += '.';
	}
	for (size_t i = 0; i < text.size();)
	{
		if (indentation(text[i]) < 4 or isBlank(text[i]))
		{
			OS << escapeProse(text[i]) << "\n";
			i++;
			continue;
		}
		size_t end = i;
		size_t margin = indentation(text[i]);
		for (size_t j = i; j < text.size(); j++)
		{
			if (isBlank(text[j]))
				continue;
			if (indentation(text[j]) < 4)
				break;
			margin = std::min(margin, indentation(text[j]));
			end = j + 1;
		}
		if (i != 0 and not isBlank(text[i - 1]))
			OS << "\n";
		// the site shows them as examples because they are rl rather than rlc
		OS << "**Example:**\n\n```rl\n";
		for (; i < end; i++)
			OS << llvm::StringRef(text[i]).drop_front(
								std::min(margin, text[i].size()))
				 << "\n";
		OS << "```\n";
		if (end < text.size() and not isBlank(text[end]))
			OS << "\n";
	}
	if (not text.empty())
		OS << "\n";
}

enum class Kind
{
	function,
	constant,
	type
};

struct Declaration
{
	Kind kind;
	std::string name;
	size_t line;
	// what is shown as code
	std::vector<std::string> code;
	std::vector<std::string> comment;
	std::vector<Declaration> methods;
	// The name of the type, which for an action is not the name of what
	// declares it.
	std::string typeName;
	// the types that @classes makes from an action
	std::vector<std::string> generated;
};

struct Section
{
	std::string title;
	std::vector<std::string> comment;
	std::vector<Declaration> declarations;
};

// Declarations are shown as they are written. The parser tells which there
// are and where, and the rest is read from the text of the file.
class Source
{
	public:
	explicit Source(llvm::StringRef text) { text.split(lines, '\n'); }

	const Lines &getLines() const { return lines; }

	// the line where the declaration of op starts
	size_t startOf(mlir::Operation *op) const
	{
		static const llvm::StringSet<> keywords = { "fun", "gen",			 "ext",
																								"cls", "enum",		 "trait",
																								"act", "const",		 "using",
																								"map", "subaction" };
		auto loc = op->getLoc()->findInstanceOf<mlir::FileLineColLoc>();
		size_t line = std::min<size_t>(loc.getLine(), lines.size()) - 1;
		auto keyword = [&](size_t i) {
			return lines[i].ltrim().take_while(
					[](char c) { return llvm::isAlpha(c); });
		};
		size_t start = line;
		while (start != 0 and
					 (isComment(lines[start]) or not keywords.contains(keyword(start))))
			start--;
		return keywords.contains(keyword(start)) ? start : line;
	}

	std::vector<std::string> commentAbove(size_t line) const
	{
		while (line != 0 and lines[line - 1].ltrim().starts_with("@"))
			line--;
		size_t begin = line;
		while (begin != 0 and isComment(lines[begin - 1]) and
					 sectionTitle(lines[begin - 1]).empty())
			begin--;
		return commentText(llvm::ArrayRef(lines).slice(begin, line - begin));
	}

	// The declaration without its body, which can have preconditions on more
	// lines.
	std::vector<std::string> signature(size_t line) const
	{
		std::vector<std::string> out;
		size_t margin = indentation(lines[line]);
		int depth = 0;
		for (; line < lines.size(); line++)
		{
			auto text = lines[line].rtrim();
			char quote = 0;
			for (size_t i = 0; i < text.size(); i++)
			{
				char c = text[i];
				if (quote != 0)
				{
					if (c == '\\')
						i++;
					else if (c == quote)
						quote = 0;
				}
				else if (c == '"' or c == '\'')
					quote = c;
				else if (c == '#')
				{
					text = text.take_front(i).rtrim();
					break;
				}
				else if (llvm::StringRef("([{").contains(c))
					depth++;
				else if (llvm::StringRef(")]}").contains(c))
					depth--;
			}
			out.push_back(text.drop_front(std::min(margin, indentation(text))).str());
			if (depth <= 0)
				break;
		}
		auto last = llvm::StringRef(out.back());
		last.consume_back(":");
		out.back() = last.rtrim().str();
		return out;
	}

	// the line after the last one of the body of a declaration
	size_t endOf(size_t line) const
	{
		size_t margin = indentation(lines[line]);
		size_t end = line + 1;
		for (size_t i = line + 1; i < lines.size(); i++)
		{
			if (isBlank(lines[i]))
				continue;
			if (indentation(lines[i]) <= margin)
				break;
			end = i + 1;
		}
		return end;
	}

	// the whole declaration
	std::vector<std::string> block(size_t line) const
	{
		std::vector<std::string> out;
		for (size_t i = line; i != endOf(line); i++)
			out.push_back(lines[i].rtrim().str());
		return out;
	}

	// Whether a function has no comment and does nothing. It is only there to
	// give a trait to a type, and the page lists the traits of each type.
	bool isMarker(size_t line) const
	{
		size_t first = line + signature(line).size();
		return commentAbove(line).empty() and first + 1 == endOf(line) and
					 lines[first].trim() == "return";
	}

	// The header of a class and its public fields. A class without fields has
	// a field named unused, which is not shown either.
	std::vector<std::string> fields(size_t line) const
	{
		auto out = signature(line);
		size_t first = line + out.size();
		size_t end = endOf(line);
		while (first < end and isBlank(lines[first]))
			first++;
		if (first >= end)
			return out;
		size_t margin = indentation(lines[first]);
		std::vector<std::string> pending;
		std::vector<std::string> shown;
		for (size_t i = first; i < end; i++)
		{
			auto text = lines[i].trim();
			if (text.empty())
			{
				pending.clear();
				continue;
			}
			if (indentation(lines[i]) > margin)
				continue;
			if (isComment(text))
			{
				pending.push_back(text.str());
				continue;
			}
			// the annotation of a function
			if (text.starts_with("@"))
				continue;
			auto name = text.split('#').first.rtrim().rtrim('.');
			name = name.substr(name.find_last_of(" >]") + 1);
			bool isFunction =
					text.starts_with("fun") and
					(text.size() > 3 and (text[3] == ' ' or text[3] == '<'));
			if (not isFunction and not name.starts_with("_") and name != "unused")
			{
				llvm::append_range(shown, pending);
				shown.push_back(text.str());
			}
			pending.clear();
			// a precondition can end with a line of its own
			if (isFunction)
				i += signature(i).size() - 1;
		}
		if (shown.empty())
			return out;
		out.back() += ":";
		for (auto &field : shown)
			out.push_back("    " + field);
		return out;
	}

	private:
	Lines lines;
};

static Declaration declare(
		const Source &source, Kind kind, llvm::StringRef name, size_t line)
{
	return Declaration{
		kind, name.str(), line, source.signature(line), source.commentAbove(line),
		{},		name.str(), {},
	};
}

// What op declares, unless it is private or not a declaration.
static bool readDeclaration(
		const Source &source, mlir::Operation &op, std::vector<Declaration> &out)
{
	using namespace mlir::rlc;
	auto add = [&](Kind kind, llvm::StringRef name) -> Declaration * {
		if (name.starts_with("_"))
			return nullptr;
		out.push_back(declare(source, kind, name, source.startOf(&op)));
		return &out.back();
	};

	if (auto header = op.getAttrOfType<mlir::StringAttr>("map_header"))
	{
		if (auto *map = add(Kind::type, header.getValue()))
			map->code = source.block(map->line);
	}
	else if (op.hasAttr("map_row"))
		return false;
	else if (auto function = mlir::dyn_cast<FunctionOp>(op))
	{
		if (not function.isInternal() and
				not source.isMarker(source.startOf(function)))
			add(Kind::function, function.getUnmangledName());
	}
	else if (auto function = mlir::dyn_cast<CompileTimeFunctionOp>(op))
	{
		// a row of a map for more than one type has a function for each of them
		auto line = source.getLines()[source.startOf(function)];
		if (not line.starts_with("map "))
			add(Kind::function, function.getUnmangledName());
	}
	// a template action function, and the lines that declare its copies
	else if (auto action = mlir::dyn_cast<ActionTemplate>(op))
		return readDeclaration(source, *action.getFunction(), out);
	else if (auto instance = mlir::dyn_cast<ActionInstance>(op))
	{
		if (auto *shown = add(Kind::type, instance.getName()))
		{
			shown->typeName = instance.getFrameName().str();
			if (instance->hasAttr("emit_classes"))
			{
				shown->code.insert(shown->code.begin(), "@classes");
				shown->generated.push_back("Any" + shown->typeName + "Action");
				shown->generated.push_back("Resumption" + shown->typeName + "Action");
			}
		}
	}
	else if (auto action = mlir::dyn_cast<ActionFunction>(op))
	{
		auto *shown = add(Kind::type, action.getUnmangledName());
		if (shown == nullptr)
			return true;
		shown->code.back() += ":";
		shown->typeName = action.getClassType().getName().str();
		bool hasClasses = action->hasAttr("emit_classes");
		if (hasClasses)
			shown->code.insert(shown->code.begin(), "@classes");
		action.walk([&](ActionStatement statement) {
			auto className =
					shown->typeName + snakeCaseToCamelCase(statement.getName());
			if (hasClasses and not llvm::is_contained(shown->generated, className))
				shown->generated.push_back(className);
			auto line = source.startOf(statement);
			for (auto &comment : source.commentAbove(line))
				shown->code.push_back("    # " + comment);
			for (auto &text : source.signature(line))
				shown->code.push_back("    " + text);
		});
		if (llvm::StringRef(shown->code.back()).ends_with(":"))
			shown->code.back().pop_back();
		if (not shown->generated.empty())
		{
			shown->generated.push_back("Any" + shown->typeName + "Action");
			shown->generated.push_back("Resumption" + shown->typeName + "Action");
		}
	}
	else if (auto declaration = mlir::dyn_cast<ClassDeclaration>(op))
	{
		auto *shown = add(Kind::type, declaration.getName());
		if (shown == nullptr)
			return true;
		shown->code = source.fields(shown->line);
		for (auto method : declaration.getBody().getOps<FunctionOp>())
			if (not method.isInternal())
				shown->methods.push_back(declare(
						source,
						Kind::function,
						method.getUnmangledName(),
						source.startOf(method)));
	}
	else if (auto trait = mlir::dyn_cast<UncheckedTraitDefinition>(op))
	{
		if (auto *shown = add(Kind::type, trait.getName()))
			shown->code = source.block(shown->line);
	}
	else if (auto declaration = mlir::dyn_cast<EnumDeclarationOp>(op))
	{
		if (auto *shown = add(Kind::type, declaration.getName()))
			shown->code = source.block(shown->line);
	}
	else if (auto alias = mlir::dyn_cast<TypeAliasOp>(op))
		add(Kind::type, alias.getName());
	else if (auto constant = mlir::dyn_cast<ConstantGlobalOp>(op))
		add(Kind::constant, constant.getName());
	else
		return false;
	return true;
}

static void printCode(
		const std::vector<std::string> &code, llvm::raw_ostream &OS)
{
	for (auto &line : code)
		OS << line << "\n";
}

// Signatures that do not fit in a page have a parameter in each line.
static std::vector<std::string> wrapSignature(
		const std::vector<std::string> &code)
{
	if (code.front().size() <= 88)
		return code;
	llvm::StringRef line = code.front();
	size_t open = line.find('(');
	if (open == llvm::StringRef::npos)
		return code;
	std::vector<std::string> out = { line.take_front(open + 1).str() };
	int depth = 0;
	size_t begin = open + 1;
	for (size_t i = begin; i < line.size(); i++)
	{
		char c = line[i];
		if (depth == 0 and (c == ',' or c == ')'))
		{
			auto parameter = line.slice(begin, i).trim();
			if (parameter.empty())
				return code;
			out.push_back("    " + parameter.str() + (c == ',' ? "," : ""));
			begin = i + 1;
			if (c == ',')
				continue;
			out.push_back(line.drop_front(i).str());
			out.insert(out.end(), code.begin() + 1, code.end());
			return out;
		}
		if (llvm::StringRef("([{<").contains(c))
			depth++;
		else if (llvm::StringRef(")]}>").contains(c))
			depth--;
	}
	return code;
}

// A block of code and its description for each function. Those without a
// description are shown together, those with the same one share it, and
// overloads follow the one that has it.
static void printFunctions(
		llvm::ArrayRef<const Declaration *> functions, llvm::raw_ostream &OS)
{
	for (size_t i = 0; i < functions.size();)
	{
		auto &first = *functions[i];
		auto belongs = [&](size_t next) {
			auto &function = *functions[next];
			if (function.comment == first.comment)
				return true;
			return function.comment.empty() and
						 function.name == functions[next - 1]->name;
		};
		OS << "```rlc\n";
		printCode(wrapSignature(first.code), OS);
		size_t next = i + 1;
		while (next < functions.size() and belongs(next))
			printCode(wrapSignature(functions[next++]->code), OS);
		OS << "```\n\n";
		printProse(first.comment, OS);
		i = next;
	}
}

// What is known of a file, and all of the page about it.
struct Module
{
	std::string name;
	std::string path;
	std::vector<std::string> comment;
	std::vector<std::string> imports;
	std::vector<Section> sections;
};

// Where the types of a library are described, and the traits they satisfy.
struct Library
{
	// the module that declares each type, and the heading that describes it
	std::map<std::string, std::pair<std::string, std::string>> types;
	std::set<std::string> modules;
	std::map<std::string, std::set<std::string>> traitsOfType;
	std::map<std::string, std::set<std::string>> typesOfTrait;

	// the path of a module in the library, without the extension
	static std::string fileOf(std::string module)
	{
		std::replace(module.begin(), module.end(), '.', '/');
		return module;
	}

	// the address of the page of a module, from the page of another
	static std::string pageOf(llvm::StringRef module, llvm::StringRef from)
	{
		std::string out;
		for (size_t i = 0; i != from.count('.'); i++)
			out += "../";
		out += module.str();
		std::replace(out.begin() + 3 * from.count('.'), out.end(), '.', '/');
		return out + ".md";
	}

	// name as code, linked to where it is described
	std::string linkToType(const std::string &name, llvm::StringRef from) const
	{
		auto found = types.find(name);
		if (found == types.end())
			return "`" + name + "`";
		auto &[module, heading] = found->second;
		auto page = module == from ? "" : pageOf(module, from);
		// the title of the page is a heading too, as string and String
		auto anchor = llvm::StringRef(heading).lower();
		if (anchor == module)
			anchor += "-1";
		return "[`" + name + "`](" + page + "#" + anchor + ")";
	}

	std::string linkToModule(const std::string &name, llvm::StringRef from) const
	{
		if (modules.count(name) == 0)
			return "`" + name + "`";
		return "[`" + name + "`](" + pageOf(name, from) + ")";
	}
};

static void printTypeList(
		llvm::StringRef intro,
		const std::map<std::string, std::set<std::string>> &lists,
		const std::string &name,
		const Module &module,
		const Library &library,
		llvm::raw_ostream &OS)
{
	auto found = lists.find(name);
	if (found == lists.end())
		return;
	std::vector<std::string> links;
	for (auto &type : found->second)
		links.push_back(library.linkToType(type, module.name));
	// what is about all enums is not listed for each of them
	auto enums = library.typesOfTrait.find("Enum");
	if (enums != library.typesOfTrait.end() and name != "Enum" and
			llvm::set_is_subset(enums->second, found->second))
	{
		llvm::erase_if(links, [&](const std::string &link) {
			return llvm::any_of(enums->second, [&](const std::string &type) {
				return link == library.linkToType(type, module.name);
			});
		});
		links.push_back("every " + library.linkToType("Enum", module.name));
	}
	OS << intro << " ";
	llvm::interleaveComma(links, OS);
	OS << ".\n\n";
}

// The name of the type of the first parameter of a function.
static llvm::StringRef firstParameter(const Declaration &function)
{
	llvm::StringRef text = function.code.front();
	text = text.substr(text.find('(')).drop_front().ltrim();
	for (llvm::StringRef qualifier : { "frm ", "ctx ", "ref " })
		text.consume_front(qualifier);
	auto name =
			text.take_while([](char c) { return llvm::isAlnum(c) or c == '_'; });
	return text.drop_front(name.size()).starts_with("[") ? "" : name;
}

using FunctionsOfType =
		std::map<std::string, llvm::SmallVector<const Declaration *>>;

// The functions that take a value of a type of the module, which are shown
// with the type.
static FunctionsOfType functionsOfTypes(const Module &module)
{
	FunctionsOfType out;
	for (auto &section : module.sections)
		for (auto &declaration : section.declarations)
			if (declaration.kind == Kind::type)
				out[declaration.typeName];
	for (auto &section : module.sections)
		for (auto &declaration : section.declarations)
			if (declaration.kind == Kind::function)
				if (auto found = out.find(firstParameter(declaration).str());
						found != out.end())
					found->second.push_back(&declaration);
	return out;
}

static void printType(
		const Declaration &declaration,
		llvm::StringRef heading,
		llvm::ArrayRef<const Declaration *> functions,
		const Module &module,
		const Library &library,
		llvm::raw_ostream &OS)
{
	OS << heading << " " << escapeProse(declaration.name) << "\n\n```rlc\n";
	printCode(declaration.code, OS);
	OS << "```\n\n";
	printProse(declaration.comment, OS);
	if (not declaration.generated.empty())
	{
		OS << "`@classes` also declares ";
		llvm::interleaveComma(
				declaration.generated, OS, [&](const std::string &name) {
					OS << "`" << name << "`";
				});
		OS << ".\n\n";
	}
	auto list = [&](llvm::StringRef intro, const auto &lists) {
		printTypeList(intro, lists, declaration.typeName, module, library, OS);
	};
	list("**Satisfies:**", library.traitsOfType);
	list("**Satisfied by:**", library.typesOfTrait);

	if (not declaration.methods.empty())
	{
		OS << heading << "# Methods of " << escapeProse(declaration.name) << "\n\n";
		llvm::SmallVector<const Declaration *> methods;
		for (auto &method : declaration.methods)
			methods.push_back(&method);
		printFunctions(methods, OS);
	}
	if (not functions.empty())
	{
		OS << heading << "# Functions on " << escapeProse(declaration.typeName)
			 << "\n\n";
		printFunctions(functions, OS);
	}
}

static void printSection(
		const Section &section,
		const FunctionsOfType &functionsOfTypes,
		const Module &module,
		const Library &library,
		llvm::raw_ostream &OS)
{
	llvm::SmallVector<const Declaration *> constants;
	llvm::SmallVector<const Declaration *> functions;
	bool hasTypes = false;
	for (auto &declaration : section.declarations)
	{
		if (declaration.kind == Kind::constant)
			constants.push_back(&declaration);
		else if (declaration.kind == Kind::type)
			hasTypes = true;
		else if (functionsOfTypes.count(firstParameter(declaration).str()) == 0)
			functions.push_back(&declaration);
	}
	if (constants.empty() and functions.empty() and not hasTypes and
			section.comment.empty())
		return;

	std::string heading = "##";
	if (not section.title.empty())
	{
		auto title = section.title;
		title[0] = llvm::toUpper(title[0]);
		OS << heading << " " << escapeProse(title) << "\n\n";
		heading += "#";
	}
	printProse(section.comment, OS);

	if (not constants.empty())
	{
		OS << heading << " Constants\n\n";
		printFunctions(constants, OS);
	}
	for (auto &declaration : section.declarations)
		if (declaration.kind == Kind::type)
			printType(
					declaration,
					heading,
					functionsOfTypes.at(declaration.typeName),
					module,
					library,
					OS);
	if (functions.empty())
		return;
	if (section.title.empty() or hasTypes or not constants.empty())
		OS << heading << " Functions\n\n";
	printFunctions(functions, OS);
}

static std::string printPage(
		const Module &module, const Library &library, llvm::StringRef sourceUrl)
{
	std::string page;
	llvm::raw_string_ostream OS(page);
	OS << "# " << escapeProse(module.name) << "\n\n";
	printProse(module.comment, OS);
	OS << "```rlc\nimport " << module.name << "\n```\n\n";
	if (not module.imports.empty())
	{
		OS << "It also imports ";
		llvm::interleaveComma(module.imports, OS, [&](const std::string &name) {
			OS << library.linkToModule(name, module.name);
		});
		OS << ".\n\n";
	}
	if (not sourceUrl.empty())
		OS << "[Source](" << sourceUrl << ")\n\n";

	auto functions = functionsOfTypes(module);
	for (auto &section : module.sections)
		printSection(section, functions, module, library, OS);
	return llvm::StringRef(page).rtrim().str() + "\n";
}

// The first sentence of the description of a module.
static std::string summaryOf(const Module &module)
{
	std::string text;
	for (auto &line : module.comment)
	{
		if (isBlank(line) or indentation(line) >= 4)
			break;
		text += (text.empty() ? "" : " ") + llvm::StringRef(line).trim().str();
	}
	auto end = llvm::StringRef(text).find(". ");
	auto sentence = llvm::StringRef(text).take_front(end).rtrim('.');
	std::string out;
	for (char c : escapeProse(sentence))
		out += c == '|' ? std::string("\\|") : std::string(1, c);
	return out;
}

// The table of the modules, for the page that presents the library.
static std::string printModules(
		const std::vector<Module> &modules, const Library &library)
{
	std::string page = "| Module | Description |\n| --- | --- |\n";
	for (auto &module : modules)
		page += "| " + library.linkToModule(module.name, "") + " | " +
						summaryOf(module) + " |\n";
	return page;
}

// The first comment that is not about a declaration describes the module.
static std::vector<std::string> moduleComment(const Source &source)
{
	auto &lines = source.getLines();
	for (size_t i = 0; i < lines.size();)
	{
		if (isBlank(lines[i]) or lines[i].starts_with("import"))
		{
			i++;
			continue;
		}
		if (not lines[i].starts_with("#") or not sectionTitle(lines[i]).empty())
			break;
		size_t begin = i;
		while (i < lines.size() and lines[i].starts_with("#"))
			i++;
		auto text = commentText(llvm::ArrayRef(lines).slice(begin, i - begin));
		if (text.empty())
			continue;
		if (i < lines.size() and not isBlank(lines[i]) and
				not lines[i].starts_with("import"))
			break;
		return text;
	}
	return {};
}

// The declarations of the file, by the section comments they follow.
static std::vector<Section> readSections(
		const Source &source, mlir::ModuleOp ast)
{
	std::vector<Section> sections(1);
	std::vector<size_t> starts = { 0 };
	auto &lines = source.getLines();
	for (size_t i = 0; i < lines.size(); i++)
	{
		auto title = sectionTitle(lines[i]);
		if (title.empty())
			continue;
		size_t end = i + 1;
		while (end < lines.size() and lines[end].starts_with("#"))
			end++;
		Section section;
		section.title = title.str();
		// otherwise it is about the declaration that follows
		if (end == lines.size() or isBlank(lines[end]))
			section.comment =
					commentText(llvm::ArrayRef(lines).slice(i + 1, end - i - 1));
		sections.push_back(std::move(section));
		starts.push_back(i);
	}

	for (auto &op : *ast.getBody())
	{
		std::vector<Declaration> found;
		if (not readDeclaration(source, op, found) or found.empty())
			continue;
		size_t section =
				llvm::upper_bound(starts, found.front().line) - starts.begin() - 1;
		sections[section].declarations.push_back(std::move(found.front()));
	}
	return sections;
}

static void printUndocumented(
		const std::vector<Section> &sections, bool hasModuleComment)
{
	auto print = [](size_t line, const llvm::Twine &what) {
		outs() << InputFilePath << ":" << line + 1 << ": " << what << "\n";
	};
	auto oneLine = [](const Declaration &declaration) {
		std::string out;
		for (auto &line : declaration.code)
			out += (out.empty() ? "" : " ") + llvm::StringRef(line).trim().str();
		return out;
	};
	if (not hasModuleComment)
		print(0, "the module");
	for (auto &section : sections)
	{
		llvm::StringRef documented;
		for (auto &declaration : section.declarations)
		{
			bool isOverload =
					declaration.kind == Kind::function and declaration.name == documented;
			if (not declaration.comment.empty())
				documented = declaration.name;
			else if (not isOverload)
				print(
						declaration.line,
						declaration.kind == Kind::type
								? declaration.code[declaration.code.front() == "@classes"]
								: oneLine(declaration));
			llvm::StringRef documentedMethod;
			for (auto &method : declaration.methods)
			{
				if (not method.comment.empty())
					documentedMethod = method.name;
				else if (method.name != documentedMethod)
					print(method.line, declaration.name + ": " + oneLine(method));
			}
		}
	}
}

static std::optional<Module> readModule(
		mlir::MLIRContext &context, llvm::StringRef path, llvm::StringRef name)
{
	auto buffer = llvm::MemoryBuffer::getFileOrSTDIN(path);
	if (!buffer)
	{
		errs() << "failed to open " << path << "\n";
		return std::nullopt;
	}

	auto text = buffer.get()->getBuffer().str();
	rlc::Parser parser(&context, text, path.str());
	mlir::OwningOpRef<mlir::ModuleOp> ast = mlir::ModuleOp::create(
			mlir::FileLineColLoc::get(&context, path, 0, 0), path);
	auto maybeAst = parser.system(*ast);
	if (!maybeAst)
	{
		errs() << path << ": " << llvm::toString(maybeAst.takeError()) << "\n";
		return std::nullopt;
	}

	Source source(text);
	Module module;
	module.name = name.str();
	module.path = path.str();
	module.comment = moduleComment(source);
	for (auto import : ast->getOps<mlir::rlc::Import>())
		module.imports.push_back(import.getText().str());
	module.sections = readSections(source, *ast);
	return module;
}

static bool writeFile(llvm::StringRef path, llvm::StringRef text)
{
	std::error_code EC;
	if (path != "-" and (createDirectories or not LibraryPath.empty()))
		EC = llvm::sys::fs::create_directories(llvm::sys::path::parent_path(path));
	if (not EC)
	{
		llvm::ToolOutputFile output(path, EC, llvm::sys::fs::OF_None);
		if (not EC)
		{
			output.os() << text;
			output.keep();
			return true;
		}
	}
	errs() << "failed to write " << path << ": " << EC.message() << "\n";
	return false;
}

// Asks the type checker which types of the library, and which of those of
// the language, satisfy each trait that is about one type.
static bool readTraits(
		mlir::MLIRContext &context,
		const std::vector<Module> &modules,
		Library &library)
{
	llvm::SmallVector<std::string, 4> includeDirs = { LibraryPath };
	llvm::SmallVector<std::string> inputs;
	for (auto &module : modules)
	{
		if (llvm::is_contained(EntryModules, module.name))
			continue;
		// The path must be written as that of an import is, which on Windows has
		// both separators. Otherwise the file is read twice.
		llvm::SmallString<128> path(LibraryPath);
		llvm::sys::path::append(path, Library::fileOf(module.name) + ".rl");
		inputs.push_back(path.str().str());
	}

	llvm::SourceMgr sourceManager;
	mlir::SourceMgrDiagnosticHandler diagnostics(sourceManager, &context);
	mlir::OwningOpRef<mlir::ModuleOp> ast =
			mlir::ModuleOp::create(mlir::UnknownLoc::get(&context), "library");
	mlir::PassManager manager(&context);
	manager.addPass(
			mlir::rlc::createParseFilePass(
					{ &includeDirs, inputs, &sourceManager, false, "" }));
	manager.addPass(mlir::rlc::createEmitEnumEntitiesPass());
	manager.addPass(mlir::rlc::createMemberFunctionsToRegularFunctionsPass());
	manager.addPass(mlir::rlc::createTypeCheckEntitiesPass());
	manager.addPass(mlir::rlc::createTypeCheckPass());
	if (manager.run(*ast).failed())
		return false;

	mlir::rlc::ModuleBuilder builder(*ast);
	std::vector<std::pair<std::string, mlir::Type>> types = {
		{ "Int", mlir::rlc::IntegerType::getInt64(&context) },
		{ "Float", mlir::rlc::FloatType::get(&context) },
		{ "Bool", mlir::rlc::BoolType::get(&context) },
		{ "Byte", mlir::rlc::IntegerType::getInt8(&context) },
		{ "StringLiteral", mlir::rlc::StringLiteralType::get(&context) },
	};
	for (auto declaration : ast->getOps<mlir::rlc::ClassDeclaration>())
		if (library.types.count(declaration.getName().str()) != 0)
			types.emplace_back(declaration.getName().str(), declaration.getType());
	for (auto action : ast->getOps<mlir::rlc::ActionFunction>())
		types.emplace_back(action.getClassType().getName(), action.getClassType());

	for (auto definition : ast->getOps<mlir::rlc::TraitDefinition>())
	{
		auto trait = definition.getMetaType();
		if (trait.getTemplateParameters().size() != 1)
			continue;
		for (auto &[name, type] : types)
		{
			if (trait
							.typeRespectsTrait(
									definition.getLoc(), type, builder.getSymbolTable())
							.failed())
				continue;
			library.traitsOfType[name].insert(trait.getName().str());
			library.typesOfTrait[trait.getName().str()].insert(name);
		}
	}
	return true;
}

static bool documentLibrary(mlir::MLIRContext &context)
{
	std::vector<std::string> paths;
	std::error_code EC;
	for (llvm::sys::fs::recursive_directory_iterator file(LibraryPath, EC), end;
			 file != end and not EC;
			 file.increment(EC))
		if (llvm::sys::path::extension(file->path()) == ".rl")
			paths.push_back(llvm::sys::path::convert_to_slash(file->path()));
	if (EC)
	{
		errs() << "failed to read " << LibraryPath << ": " << EC.message() << "\n";
		return false;
	}

	auto root = llvm::sys::path::convert_to_slash(LibraryPath);
	root = llvm::StringRef(root).rtrim('/').str() + "/";
	Library library;
	std::vector<Module> modules;
	for (auto &path : paths)
	{
		llvm::StringRef file = path;
		file.consume_front(root);
		file.consume_back(".rl");
		auto name = file.str();
		std::replace(name.begin(), name.end(), '/', '.');
		auto module = readModule(context, path, name);
		if (not module)
			return false;
		library.modules.insert(name);
		for (auto &section : module->sections)
			for (auto &declaration : section.declarations)
				if (declaration.kind == Kind::type)
					library.types[declaration.typeName] = { name, declaration.name };
		modules.push_back(std::move(*module));
	}
	llvm::sort(modules, [](const Module &l, const Module &r) {
		return l.name < r.name;
	});
	if (not readTraits(context, modules, library))
		return false;

	llvm::StringRef output = OutputFilePath;
	for (auto &module : modules)
	{
		auto file = module.path.substr(root.size());
		auto url = SourceUrl.empty() ? "" : SourceUrl + "/" + file;
		auto page = output.str() + "/" + Library::pageOf(module.name, "");
		if (not writeFile(page, printPage(module, library, url)))
			return false;
	}
	return writeFile(
			output.str() + "/modules.md", printModules(modules, library));
}

int main(int argc, char *argv[])
{
	llvm::cl::HideUnrelatedOptions(Category);
	cl::ParseCommandLineOptions(argc, argv);

	mlir::MLIRContext context(mlir::MLIRContext::Threading::DISABLED);
	mlir::DialectRegistry registry;
	registry.insert<mlir::BuiltinDialect, mlir::rlc::RLCDialect>();
	context.appendDialectRegistry(registry);
	context.loadAllAvailableDialects();

	if (not LibraryPath.empty())
		return documentLibrary(context) ? 0 : 1;

	std::string name = ModuleName;
	if (name.empty())
		name = llvm::sys::path::stem(InputFilePath).str();
	auto module = readModule(context, InputFilePath, name);
	if (not module)
		return 1;
	if (Undocumented)
	{
		printUndocumented(module->sections, not module->comment.empty());
		return 0;
	}
	return writeFile(OutputFilePath, printPage(*module, Library(), SourceUrl))
						 ? 0
						 : 1;
}
