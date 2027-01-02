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
#include "rlc/lsp/LSP.hpp"

#include "llvm/ADT/StringExtras.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"
#include "mlir/Pass/PassManager.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/dialect/Passes.hpp"
#include "rlc/dialect/Types.hpp"
#include "rlc/dialect/TemplateActions.hpp"
#include "rlc/lsp/TypeMentions.hpp"
#include "rlc/parser/MultiFileParser.hpp"
#include "rlc/utils/Error.hpp"

using namespace mlir::rlc::lsp;

static llvm::lsp::Position locToPos(mlir::Location location)
{
	auto castedBegin = mlir::cast<mlir::FileLineColLoc>(location);
	return llvm::lsp::Position(
			static_cast<int>(castedBegin.getLine()) - 1,
			static_cast<int>(castedBegin.getColumn()) - 1);
}

static llvm::Expected<llvm::lsp::Location> locToLoc(mlir::Location location)
{
	auto castedBegin = mlir::cast<mlir::FileLineColLoc>(location);
	llvm::SmallString<128> path(castedBegin.getFilename());
	if (auto error = llvm::sys::fs::make_absolute(path))
		return llvm::errorCodeToError(error);
	llvm::sys::path::remove_dots(path, true);
	auto uri = llvm::lsp::URIForFile::fromFile(path);
	if (not uri)
		return uri.takeError();

	return llvm::lsp::Location(
			*uri, llvm::lsp::Range(locToPos(location), locToPos(location)));
}

static std::string absolutePath(llvm::StringRef file)
{
	llvm::SmallString<128> path(file);
	(void) llvm::sys::fs::make_absolute(path);
	llvm::sys::path::remove_dots(path, true);
	return path.str().str();
}

static llvm::lsp::Range locsToRange(mlir::Location begin, mlir::Location end)
{
	auto toReturn = llvm::lsp::Range(locToPos(begin), locToPos(end));
	// if the range goes backward, say that it is a one character wide range
	// starting from the known start
	if (toReturn.end.character < toReturn.start.character)
		toReturn.end.character = toReturn.start.character + 1;
	return toReturn;
}

static llvm::lsp::Diagnostic rlcDiagToLSPDiag(
		const mlir::rlc::lsp::Diagnostic &diag)
{
	llvm::lsp::Diagnostic toReturn;

	toReturn.message = diag.text;
	if (diag.severity == mlir::DiagnosticSeverity::Error)
		toReturn.severity = llvm::lsp::DiagnosticSeverity::Error;
	else if (diag.severity == mlir::DiagnosticSeverity::Warning)
		toReturn.severity = llvm::lsp::DiagnosticSeverity::Warning;
	else if (diag.severity == mlir::DiagnosticSeverity::Note)
		toReturn.severity = llvm::lsp::DiagnosticSeverity::Information;
	else if (diag.severity == mlir::DiagnosticSeverity::Remark)
		toReturn.severity = llvm::lsp::DiagnosticSeverity::Hint;

	auto endPos = locToPos(diag.location);
	endPos.character = endPos.character + 1;
	toReturn.range = llvm::lsp::Range(locToPos(diag.location), endPos);

	return toReturn;
}

// the type as one writes it, with paths in their short form
static std::string writtenType(mlir::Type type)
{
	if (type == nullptr)
		return "";
	// types that were not checked, because of an error, cannot be serialized
	bool isChecked = true;
	type.walk([&](mlir::Type inner) {
		isChecked &= mlir::isa<mlir::rlc::RLCSerializable>(inner);
	});
	auto serializable = mlir::dyn_cast<mlir::rlc::RLCSerializable>(type);
	if (not isChecked or not serializable)
		return mlir::rlc::prettyType(type);

	std::string text;
	llvm::raw_string_ostream OS(text);
	mlir::rlc::SerializationContext ctx;
	serializable.rlc_serialize(OS, ctx);
	return text;
}

// the type declared at a position of the file of the module, and not of the
// files it imports
static mlir::rlc::TypeDeclarer getTypeDeclarer(
		mlir::ModuleOp module, llvm::lsp::Position pos)
{
	auto file = mlir::cast<mlir::FileLineColLoc>(module.getLoc()).getFilename();
	for (auto decl : module.getOps<mlir::rlc::TypeDeclarer>())
	{
		if (not decl.getDeclarationLocation().has_value())
			continue;
		auto loc = *decl.getDeclarationLocation();
		if (loc.getStart().getFilename() == file and
				locsToRange(loc.getStart(), loc.getEnd()).contains(pos))
			return decl;
	}
	return nullptr;
}

// Statements can be written after a return, as while adding one to the end of a
// function, and would stop everything else from being checked. The return is
// reported, and put last.
static void moveReturnsLast(mlir::ModuleOp module)
{
	llvm::SmallVector<mlir::rlc::ReturnStatement> early;
	module.walk([&](mlir::rlc::ReturnStatement statement) {
		if (&statement->getBlock()->back() != statement.getOperation())
			early.push_back(statement);
	});
	for (auto statement : early)
	{
		auto &last = statement->getBlock()->back();
		// one that the parser adds when it stops at an error is not an error
		if (not mlir::isa<mlir::rlc::Yield>(last) or
				last.getPrevNode() != statement.getOperation())
			mlir::emitError(
					statement.getLoc(),
					"Return statement should be the last statement of its code block.");
		if (mlir::isa<mlir::rlc::ReturnStatement>(last))
		{
			statement.erase();
			continue;
		}
		statement->moveAfter(&last);
		if (last.hasTrait<mlir::OpTrait::IsTerminator>())
			last.erase();
	}
}

// where the statements of a block end, which may be after its return
static mlir::FileLineColLoc lastLocation(mlir::Block &block)
{
	auto location = mlir::cast<mlir::FileLineColLoc>(block.back().getLoc());
	if (auto *previous = block.back().getPrevNode())
		if (auto other = mlir::dyn_cast<mlir::FileLineColLoc>(previous->getLoc());
				other and other.getFilename() == location.getFilename() and
				other.getLine() > location.getLine())
			return other;
	return location;
}

class mlir::rlc::lsp::LSPModuleInfoImpl
{
	public:
	~LSPModuleInfoImpl()
	{
		// it refers to the module
		mentions.reset();
		module->erase();
	}
	explicit LSPModuleInfoImpl(
			llvm::StringRef path, llvm::StringRef contents, LSPContext &lspContext)
			: context(mlir::MLIRContext::Threading::DISABLED),
				path(path.str()),
				diagnosticHandler(
						&context,
						[this](mlir::Diagnostic &diagnostic) {
							std::string text;
							llvm::raw_string_ostream stream(text);
							diagnostic.print(stream);
							stream.flush();
							diagnostics.emplace_back(
									mlir::rlc::lsp::Diagnostic{ text,
																							diagnostic.getLocation(),
																							diagnostic.getSeverity() });
						}),
				module(
						mlir::ModuleOp::create(
								mlir::FileLineColLoc::get(&context, path, 0, 0), path)),
				currentFileContent(contents.str()),
				lspContext(&lspContext)
	{
		Registry.insert<mlir::BuiltinDialect, mlir::rlc::RLCDialect>();
		context.appendDialectRegistry(Registry);
		context.loadAllAvailableDialects();
		loadFile(path, contents, lspContext);
		walkWritten([this](mlir::rlc::DeclarationStatement decl) {
			auto yieldLoc = mlir::cast<mlir::FileLineColLoc>(
					decl.getBody().back().getTerminator()->getLoc());
			auto loc = mlir::cast<mlir::FileLineColLoc>(decl.getLoc());
			declarations.emplace_back(
					locsToRange(loc, yieldLoc), decl.getOperation());
		});
		walkWritten([this](mlir::rlc::FunctionOp decl) {
			if (decl.getBody().empty())
				return;
			auto firstInstructionLoc = mlir::cast<mlir::FileLineColLoc>(
					decl.getBody().front().front().getLoc());
			auto loc = mlir::cast<mlir::FileLineColLoc>(decl.getLoc());
			declarations.emplace_back(
					locsToRange(loc, firstInstructionLoc), decl.getOperation());
			auto yieldLoc = lastLocation(decl.getBody().front());
			functionAndActionFunctions.emplace_back(
					locsToRange(loc, yieldLoc), decl.getOperation());
			// increment the range by one so that if the user
			// writes the first empty line after the function it thinks
			// it belongs to the function
			functionAndActionFunctions.back().first.end.line++;
		});
		walkWritten([this](mlir::rlc::CompileTimeFunctionOp decl) {
			auto &body = decl.getBody();
			if (body.empty() or body.front().empty())
				return;
			auto firstInstructionLoc =
					mlir::cast<mlir::FileLineColLoc>(body.front().front().getLoc());
			auto loc = mlir::cast<mlir::FileLineColLoc>(decl.getLoc());
			declarations.emplace_back(
					locsToRange(loc, firstInstructionLoc), decl.getOperation());
			auto lastLoc =
					mlir::cast<mlir::FileLineColLoc>(body.front().back().getLoc());
			functionAndActionFunctions.emplace_back(
					locsToRange(loc, lastLoc), decl.getOperation());
			functionAndActionFunctions.back().first.end.line++;
		});
		walkWritten([this](mlir::rlc::ActionFunction decl) {
			if (decl.getBody().empty())
				return;
			auto firstInstructionLoc = mlir::cast<mlir::FileLineColLoc>(
					decl.getBody().front().front().getLoc());
			auto loc = mlir::cast<mlir::FileLineColLoc>(decl.getLoc());
			declarations.emplace_back(
					locsToRange(loc, firstInstructionLoc), decl.getOperation());
			auto yieldLoc = lastLocation(decl.getBody().front());
			functionAndActionFunctions.emplace_back(
					locsToRange(loc, yieldLoc), decl.getOperation());
		});
		walkWritten([this](mlir::rlc::ActionStatement decl) {
			if (decl->getNextNode() == nullptr)
				return;
			auto firstInstructionLoc =
					mlir::cast<mlir::FileLineColLoc>(decl->getNextNode()->getLoc());
			auto loc = mlir::cast<mlir::FileLineColLoc>(decl.getLoc());

			declarations.emplace_back(
					locsToRange(loc, firstInstructionLoc), decl.getOperation());
		});
		walkWritten([this](mlir::rlc::UncheckedEnumUse enumUse) {
			if (enumUse->getNextNode() == nullptr)
				return;
			auto firstInstructionLoc =
					mlir::cast<mlir::FileLineColLoc>(enumUse->getNextNode()->getLoc());
			auto loc = mlir::cast<mlir::FileLineColLoc>(enumUse.getLoc());
			enumUses.emplace_back(locsToRange(loc, firstInstructionLoc), enumUse);
			enumUses.back().first.end.character++;
		});
		walkWritten([this](mlir::rlc::CallOp decl) {
			if (decl->getNextNode() == nullptr)
				return;
			auto nextInst =
					mlir::cast<mlir::FileLineColLoc>(decl->getNextNode()->getLoc());
			auto loc = mlir::cast<mlir::FileLineColLoc>(decl.getLoc());
			declarations.emplace_back(
					locsToRange(loc, nextInst), decl.getOperation());
		});

		walkWritten([this](mlir::rlc::UnresolvedMemberAccess decl) {
			if (decl->getNextNode() == nullptr)
				return;
			auto nextInst =
					mlir::cast<mlir::FileLineColLoc>(decl->getNextNode()->getLoc());
			auto loc = mlir::cast<mlir::FileLineColLoc>(decl.getLoc());

			memberAcceses.emplace_back(
					locsToRange(loc, nextInst), decl.getOperation());
			memberAcceses.back().first.end.character++;
		});

		walkWritten([this](mlir::rlc::MemberAccess decl) {
			if (decl->getNextNode() == nullptr)
				return;
			auto nextInst =
					mlir::cast<mlir::FileLineColLoc>(decl->getNextNode()->getLoc());
			auto loc = mlir::cast<mlir::FileLineColLoc>(decl.getLoc());
			memberAcceses.emplace_back(
					locsToRange(loc, nextInst), decl.getOperation());
			memberAcceses.back().first.end.character++;
		});
	}

	// Visits the operations that are in the source. Copies of template action
	// functions are where their template is, which is visited.
	template<typename Visit>
	void walkWritten(Visit visit)
	{
		using Op = typename llvm::function_traits<Visit>::template arg_t<0>;
		module.walk([&](Op op) {
			auto action = op->template getParentOfType<mlir::rlc::ActionFunction>();
			if constexpr (std::is_same_v<Op, mlir::rlc::ActionFunction>)
				action = op;
			if (not action or not mlir::rlc::getActionInstance(action))
				visit(op);
		});
	}

	mlir::ModuleOp getModule() const { return module; }

	TypeMentions &getMentions()
	{
		if (not mentions)
			mentions = std::make_unique<TypeMentions>(module, currentFileContent);
		return *mentions;
	}

	// the identifier at a position of the file, which refers to its content
	llvm::StringRef identifierAt(const llvm::lsp::Position &pos)
	{
		auto line = lineOfPosition(pos);
		line.consume_front("\n");
		auto identifier = [](char c) { return llvm::isAlnum(c) or c == '_'; };
		size_t start = pos.character;
		if (start >= line.size() or not identifier(line[start]))
			return "";
		while (start and identifier(line[start - 1]))
			--start;
		return line.drop_front(start).take_while(identifier);
	}

	// What the name at a position refers to, when it is in a type, when it is
	// the field of a member access, or when it is where a type, a field or a map
	// is declared. result is what a call to a map gives.
	mlir::Operation *namedAt(
			const llvm::lsp::Position &pos, mlir::Type *result = nullptr)
	{
		if (const auto *mention = getMentions().at(pos))
		{
			if (result)
				*result = mention->result;
			return mention->target;
		}
		auto name = identifierAt(pos);
		if (name.empty())
			return nullptr;
		if (getTypeDeclarer(module, pos))
			return getMentions().named(name);

		mlir::Operation *found = nullptr;
		module.walk([&](mlir::Operation *op) {
			if (auto range =
							op->getAttrOfType<mlir::rlc::SourceRangeAttr>("map_name_range");
					range and opIsInSameFile(op) and
					llvm::lsp::Range(
							locToPos(range.getStart()), locToPos(range.getEnd()))
							.contains(pos))
				found = getMentions().compileTimeFunctionNamed(name);
			if (auto field = mlir::dyn_cast<mlir::rlc::ClassFieldDeclaration>(op);
					field and field.getDeclaration().getName() == name and
					sameLineAsOp(pos, op))
				found = op;
		});
		if (found)
			return found;

		for (auto instance : module.getOps<mlir::rlc::ActionInstance>())
		{
			auto isAt = [&](std::optional<mlir::rlc::SourceRangeAttr> range) {
				return range and opIsInSameFile(instance) and
							 llvm::lsp::Range(
									 locToPos(range->getStart()), locToPos(range->getEnd()))
									 .contains(pos);
			};
			if (isAt(instance.getNameLocation()) or isAt(instance.getFrameLocation()))
				return instance;
			if (isAt(instance.getTemplateLocation()))
				if (auto action = mlir::rlc::findActionTemplate(
								module, instance.getTemplateName()))
					return action.getFunction();
		}

		walkWritten([&](mlir::rlc::MemberAccess access) {
			// the access is where its dot is
			int start = locToPos(access.getLoc()).character + 1;
			if (sameLineAsOp(pos, access) and memberName(access) == name and
					start <= pos.character and
					pos.character < start + static_cast<int>(name.size()))
				found = fieldOf(access);
		});
		return found;
	}

	static llvm::StringRef memberName(mlir::rlc::MemberAccess access)
	{
		auto cls = mlir::dyn_cast<mlir::rlc::ClassType>(
				mlir::rlc::decayCtxFrmType(access.getValue().getType()));
		if (not cls or not cls.isInitialized() or
				access.getMemberIndex() >= cls.getMembers().size())
			return "";
		return cls.getMembers()[access.getMemberIndex()].getName();
	}

	mlir::Operation *fieldOf(mlir::rlc::MemberAccess access)
	{
		return getMentions().fieldOf(
				access.getValue().getType(), memberName(access));
	}

	// zero based positions
	mlir::Operation *getOperation(
			const llvm::lsp::Position &pos, mlir::Type *result = nullptr)
	{
		if (auto *decl = namedAt(pos, result))
			return decl;
		for (const auto &pair :
				 llvm::make_range(declarations.rbegin(), declarations.rend()))
		{
			if (pair.first.contains(pos) and opIsInSameFile(pair.second))
				return pair.second;
		}
		return nullptr;
	}

	mlir::rlc::UncheckedEnumUse getNearestEnumUse(const llvm::lsp::Position &pos)
	{
		for (const auto &pair :
				 llvm::make_range(enumUses.rbegin(), enumUses.rend()))
		{
			if (pair.first.contains(pos) and opIsInSameFile(pair.second))
				return pair.second;
		}
		return nullptr;
	}

	mlir::Operation *getNearestMemberAccess(const llvm::lsp::Position &pos)
	{
		for (const auto &pair :
				 llvm::make_range(memberAcceses.rbegin(), memberAcceses.rend()))
		{
			if (pair.first.contains(pos) and opIsInSameFile(pair.second))
				return pair.second;
		}
		return nullptr;
	}

	bool opIsInSameFile(mlir::Operation *op)
	{
		return mlir::cast<mlir::FileLineColLoc>(op->getLoc()).getFilename() ==
					 mlir::cast<mlir::FileLineColLoc>(this->module->getLoc())
							 .getFilename();
	}

	mlir::Operation *getEnclosingFunction(const llvm::lsp::Position &pos)
	{
		for (const auto &pair : llvm::make_range(
						 functionAndActionFunctions.rbegin(),
						 functionAndActionFunctions.rend()))
		{
			if (pair.first.contains(pos) and opIsInSameFile(pair.second))
				return pair.second;
		}
		return nullptr;
	}

	// Whether function is a move of a template action function, or its is_done,
	// which are called on its frame.
	bool isMoveOfTemplate(mlir::rlc::FunctionOp function)
	{
		return function->hasAttr(mlir::rlc::actionTemplatePartAttr) and
					 not mlir::rlc::findActionTemplate(
							 module, function.getUnmangledName());
	}

	mlir::LogicalResult getCompleteFunction(
			const llvm::lsp::Position &completePos, llvm::lsp::CompletionList &list)
	{
		auto *fun = getEnclosingFunction(completePos);
		if (fun == nullptr)
		{
			return mlir::failure();
		}
		using KeyType = std::pair<std::string, const void *>;
		std::set<KeyType> alreadyEmitted;
		auto registerArgument = [&](llvm::StringRef name,
																mlir::Type t,
																mlir::rlc::FunctionInfoAttr info) {
			KeyType key(name.str(), t.getAsOpaquePointer());
			if (alreadyEmitted.contains(key))
				return;

			alreadyEmitted.insert(key);
			llvm::lsp::CompletionItem item;
			item.label = name.str();
			item.kind = llvm::lsp::CompletionItemKind::Variable;
			item.insertTextFormat = llvm::lsp::InsertTextFormat::PlainText;
			if (auto casted = mlir::dyn_cast<mlir::FunctionType>(t);
					casted and info != nullptr)
			{
				item.detail = prettyPrintFunctionTypeWithNameArgs(casted, info);
			}
			else
				item.detail = prettyType(t);
			list.items.push_back(item);
		};
		if (auto casted = mlir::dyn_cast<mlir::rlc::FunctionOp>(fun);
				casted and not casted.getBody().empty())
		{
			for (auto arg :
					 llvm::zip(casted.getArgNames(), casted.getType().getInputs()))
			{
				registerArgument(std::get<0>(arg), std::get<1>(arg), nullptr);
			}
		}

		if (auto casted = mlir::dyn_cast<mlir::rlc::CompileTimeFunctionOp>(fun))
		{
			for (auto arg : llvm::zip(
							 casted.getArgNames(), casted.getFunctionType().getInputs()))
				registerArgument(std::get<0>(arg), std::get<1>(arg), nullptr);
		}

		if (auto casted = mlir::dyn_cast<mlir::rlc::ActionFunction>(fun);
				casted and not casted.getBody().empty())
		{
			for (auto arg :
					 llvm::zip(casted.getArgNames(), casted.getType().getInputs()))
			{
				registerArgument(std::get<0>(arg), std::get<1>(arg), nullptr);
			}
		}

		fun->walk([&](mlir::rlc::DeclarationStatement statement) {
			registerArgument(statement.getSymName(), statement.getType(), nullptr);
		});

		for (auto op : module.getOps<mlir::rlc::ActionFunction>())
			registerArgument(op.getUnmangledName(), op.getType(), nullptr);

		for (auto op : module.getOps<mlir::rlc::FunctionOp>())
			if (not op.getIsMemberFunction() and not isMoveOfTemplate(op))
				registerArgument(op.getUnmangledName(), op.getType(), op.getInfo());

		for (auto op : module.getOps<mlir::rlc::ConstantGlobalOp>())
			registerArgument(op.getName(), op.getType(), nullptr);

		return mlir::success();
	}

	// the functions that can be an argument of a Function parameter
	void getFunctions(llvm::lsp::CompletionList &list)
	{
		llvm::StringSet<> emitted;
		module.walk([&](mlir::rlc::FunctionOp op) {
			if (mlir::isa<mlir::rlc::UncheckedTraitDefinition>(op->getParentOp()))
				return;
			// A trait can use a private implementation from another file,
			// but a Function argument must name a visible function.
			if (op.getUnmangledName().starts_with("_") and not opIsInSameFile(op))
				return;
			auto name = op.getUnmangledName().str();
			if (op.getIsMemberFunction())
			{
				std::string owner;
				if (auto cls =
								mlir::dyn_cast<mlir::rlc::ClassDeclaration>(op->getParentOp()))
					owner = cls.getName().str();
				else if (op.getFunctionType().getNumInputs() != 0)
					owner = getMentions().headOf(op.getFunctionType().getInput(0));
				if (owner.empty())
					return;
				name = owner + "::" + name;
			}
			if (not emitted.insert(name).second)
				return;
			llvm::lsp::CompletionItem item;
			item.label = name;
			item.kind = llvm::lsp::CompletionItemKind::Function;
			item.insertTextFormat = llvm::lsp::InsertTextFormat::PlainText;
			item.detail = prettyPrintFunctionTypeWithNameArgs(
					op.getFunctionType(), op.getInfo());
			list.items.push_back(item);
		});
	}

	// What can be written before the name of a template parameter: a trait, or
	// the type of a value. Those of an act are always types.
	void getParameterKinds(
			llvm::lsp::CompletionList &list, llvm::StringRef keyword)
	{
		auto add = [&](llvm::StringRef name, llvm::lsp::CompletionItemKind kind) {
			llvm::lsp::CompletionItem item;
			item.label = name.str();
			item.kind = kind;
			list.items.push_back(item);
		};
		for (const auto &trait : getMentions().traitNames(
						 /*withArguments=*/keyword == "act" or keyword == "fun"))
			add(trait, llvm::lsp::CompletionItemKind::Interface);
		if (keyword == "act")
			return;
		if (keyword == "cls")
			add("Exactly", llvm::lsp::CompletionItemKind::Keyword);
		for (llvm::StringRef name :
				 { "Function", "StringLiteral", "Int", "Byte", "Float", "Bool" })
			add(name, llvm::lsp::CompletionItemKind::TypeParameter);
		for (auto op : module.getOps<mlir::rlc::ClassDeclaration>())
			if (not op.getName().empty() and op.getTemplateParameters().empty())
				add(op.getName(), llvm::lsp::CompletionItemKind::TypeParameter);
		for (auto op : module.getOps<mlir::rlc::TypeAliasOp>())
			add(op.getName(), llvm::lsp::CompletionItemKind::TypeParameter);
	}

	// with an argument, only those that it may accept
	void getTypes(
			llvm::lsp::CompletionList &list,
			const TemplateArgument *argument = nullptr)
	{
		auto fits = [&](llvm::StringRef name) {
			return argument == nullptr or getMentions().mayImplement(name, *argument);
		};
		for (llvm::StringRef name : { "Int", "Byte", "Float", "Bool" })
		{
			if (not fits(name))
				continue;
			llvm::lsp::CompletionItem toReturn;
			toReturn.kind = llvm::lsp::CompletionItemKind::TypeParameter;
			toReturn.label = name;
			list.items.push_back(toReturn);
		}

		for (mlir::rlc::ClassDeclaration op :
				 module.getOps<mlir::rlc::ClassDeclaration>())
		{
			// the frame of an action function has no name until it is written
			if (op.getName().empty() or not fits(op.getName()))
				continue;
			llvm::lsp::CompletionItem toReturn;
			toReturn.kind = llvm::lsp::CompletionItemKind::TypeParameter;
			toReturn.label = op.getName().str();
			toReturn.detail = "<";
			if (op.getTemplateParameters().size() > 1)
				for (auto parameter : llvm::drop_end(op.getTemplateParameters()))
					toReturn.detail +=
							prettyType(mlir::cast<mlir::TypeAttr>(parameter).getValue()) +
							", ";
			auto params = op.getTemplateParameters();
			if (not params.empty())
				toReturn.detail += prettyType(
						mlir::cast<mlir::TypeAttr>(params[params.size() - 1]).getValue());
			toReturn.detail += ">";
			list.items.push_back(toReturn);
		}

		for (mlir::rlc::TypeAliasOp op : module.getOps<mlir::rlc::TypeAliasOp>())
		{
			if (not fits(op.getName()))
				continue;
			llvm::lsp::CompletionItem toReturn;
			toReturn.kind = llvm::lsp::CompletionItemKind::TypeParameter;
			toReturn.label = op.getName();
			list.items.push_back(toReturn);
		}
		// a map has a function for each rule
		llvm::StringSet<> maps;
		for (auto op : module.getOps<mlir::rlc::CompileTimeFunctionOp>())
		{
			if ((op->hasAttr("map_row") or op->hasAttr("map_extra")) and
					not maps.insert(op.getUnmangledName()).second)
				continue;
			if (argument and
					not getMentions().mayGive(op.getUnmangledName(), *argument))
				continue;
			llvm::lsp::CompletionItem toReturn;
			toReturn.kind = llvm::lsp::CompletionItemKind::Function;
			toReturn.label = op.getUnmangledName().str();
			toReturn.detail = prettyType(op.getFunctionType());
			list.items.push_back(toReturn);
		}
		if (argument == nullptr)
			getIntConstants(list);
	}

	void getIntConstants(llvm::lsp::CompletionList &list)
	{
		for (mlir::rlc::ConstantGlobalOp op :
				 module.getOps<mlir::rlc::ConstantGlobalOp>())
		{
			if (op.getResult().getType() !=
							mlir::rlc::IntegerType::getInt64(op.getContext()) or
					not mlir::isa<mlir::IntegerAttr>(op.getValues()))
				continue;
			llvm::lsp::CompletionItem toReturn;
			toReturn.kind = llvm::lsp::CompletionItemKind::TypeParameter;
			toReturn.label = op.getName();
			toReturn.detail = prettyType(op.getType());
			list.items.push_back(toReturn);
		}
	}

	bool sameLineAsOp(const llvm::lsp::Position &completePos, mlir::Operation *op)
	{
		auto opLoc = mlir::cast<mlir::FileLineColLoc>(op->getLoc());
		auto moduleLoc = mlir::cast<mlir::FileLineColLoc>(module.getLoc());
		if (static_cast<int>(opLoc.getLine()) != completePos.line + 1)
			return false;
		if (opLoc.getFilename() != moduleLoc.getFilename())
			return false;
		return true;
	}

	llvm::StringRef lineOfPosition(const llvm::lsp::Position &completePos) const
	{
		auto line = completePos.line;
		size_t current_pos = 0;
		llvm::StringRef currentLine = currentFileContent;
		while (line != 0 and current_pos != llvm::StringRef::npos)
		{
			current_pos = currentLine.find('\n', current_pos + 1);
			line--;
		}
		if (current_pos == llvm::StringRef::npos)
			return "";

		size_t end = currentLine.find('\n', current_pos + 1);
		if (end == llvm::StringRef::npos)
			end = currentLine.end() - currentLine.begin();
		return currentLine.substr(current_pos, end - current_pos);
	}

	// the fields of a class and their values, between its braces, and what a
	// class accepts as template argument
	mlir::LogicalResult getCompleteLiteral(
			const llvm::lsp::Position &completePos, llvm::lsp::CompletionList &list)
	{
		llvm::StringRef text = currentFileContent;
		size_t lineStart = 0;
		for (int line = 0; line != completePos.line; line++)
		{
			lineStart = text.find('\n', lineStart);
			if (lineStart == llvm::StringRef::npos)
				return mlir::failure();
			lineStart++;
		}
		text = text.take_front(lineStart + completePos.character);
		if (auto keyword = getMentions().declaresParameterOf(text))
		{
			getParameterKinds(list, *keyword);
			return mlir::success();
		}
		auto suggestions = getMentions().insideLiteral(text);
		if (not suggestions)
		{
			auto argument = getMentions().templateArgumentAfter(text);
			if (not argument)
				return mlir::failure();
			if (argument->kind == TemplateArgument::Kind::type)
			{
				getTypes(list, argument->trait.empty() ? nullptr : &*argument);
				return mlir::success();
			}
			if (argument->kind == TemplateArgument::Kind::function)
			{
				getFunctions(list);
				return mlir::success();
			}
			suggestions.emplace();
			if (not getMentions().addValuesOf(argument->valueType, *suggestions))
				return mlir::failure();
			if (mlir::isa<mlir::rlc::IntegerType>(argument->valueType))
				getIntConstants(list);
			// a member can be written after the name of its enum too
			std::vector<LiteralSuggestion> enums;
			for (const auto &member : *suggestions)
				if (member.kind == LiteralSuggestion::Kind::enumMember and
						(enums.empty() or enums.back().type != member.type))
					enums.push_back({ getMentions().headOf(member.type),
														LiteralSuggestion::Kind::type,
														member.type });
			llvm::append_range(*suggestions, enums);
		}

		using Kind = LiteralSuggestion::Kind;
		for (const auto &suggestion : *suggestions)
		{
			llvm::lsp::CompletionItem item;
			item.label = suggestion.name;
			item.insertTextFormat = llvm::lsp::InsertTextFormat::PlainText;
			item.detail = writtenType(suggestion.type);
			switch (suggestion.kind)
			{
				case Kind::field:
					item.kind = llvm::lsp::CompletionItemKind::Field;
					break;
				case Kind::enumMember:
					item.kind = llvm::lsp::CompletionItemKind::EnumMember;
					break;
				case Kind::type:
					item.kind = llvm::lsp::CompletionItemKind::Class;
					break;
				case Kind::keyword:
					item.kind = llvm::lsp::CompletionItemKind::Keyword;
					break;
			}
			list.items.push_back(item);
		}
		return mlir::success();
	}

	// Whether text is as act pick_round -> PickRound = ro, which has an error
	// until the template is written.
	static bool isActionInstance(llvm::StringRef text)
	{
		auto [declared, name] = text.split('=');
		if (declared.size() == text.size() or
				not declared.trim().consume_front("act "))
			return false;
		auto [function, frame] = declared.split("->");
		return not frame.empty() and not function.contains('(') and
					 not name.contains('<');
	}

	mlir::LogicalResult getCompleteType(
			const llvm::lsp::Position &completePos, llvm::lsp::CompletionList &list)
	{
		auto line = lineOfPosition(completePos);
		line.consume_front("\n");
		auto fields = getMentions().fieldsAfterPath(
				line.take_front(completePos.character));
		for (const auto &[name, type] : fields)
		{
			llvm::lsp::CompletionItem item;
			item.label = name;
			item.kind = llvm::lsp::CompletionItemKind::Field;
			item.insertTextFormat = llvm::lsp::InsertTextFormat::PlainText;
			item.detail = writtenType(type);
			list.items.push_back(item);
		}
		if (not fields.empty())
			return mlir::success();

		if (getCompleteLiteral(completePos, list).succeeded())
			return mlir::success();

		if (isActionInstance(line.take_front(completePos.character)))
		{
			for (auto action : module.getOps<mlir::rlc::ActionTemplate>())
			{
				llvm::lsp::CompletionItem item;
				item.label = action.getFunction().getUnmangledName().str();
				item.kind = llvm::lsp::CompletionItemKind::Function;
				item.insertTextFormat = llvm::lsp::InsertTextFormat::PlainText;
				list.items.push_back(item);
			}
			return mlir::success();
		}

		mlir::Operation *construct = nullptr;

		module.walk([&](mlir::Operation *current) {
			if (auto op = llvm::dyn_cast<mlir::rlc::DeclarationStatement>(current))
				if (sameLineAsOp(completePos, op) and
						not lineOfPosition(completePos).contains(" ="))
				{
					construct = op;
					return mlir::WalkResult::interrupt();
				}

			if (auto op = llvm::dyn_cast<mlir::rlc::FunctionOp>(current))
				if (sameLineAsOp(completePos, op))
				{
					construct = op;
					return mlir::WalkResult::interrupt();
				}

			if (auto op = llvm::dyn_cast<mlir::rlc::ActionFunction>(current))
			{
				if (mlir::rlc::getActionInstance(op))
					return mlir::WalkResult::skip();
				if (sameLineAsOp(completePos, op))
				{
					construct = op;
					return mlir::WalkResult::interrupt();
				}
			}

			if (auto op = llvm::dyn_cast<mlir::rlc::ActionStatement>(current))
				if (sameLineAsOp(completePos, op))
				{
					construct = op;
					return mlir::WalkResult::interrupt();
				}

			if (auto op = llvm::dyn_cast<mlir::rlc::TypeAliasOp>(current))
				if (sameLineAsOp(completePos, op))
				{
					construct = op;
					return mlir::WalkResult::interrupt();
				}

			if (auto op = llvm::dyn_cast<mlir::rlc::CompileTimeFunctionOp>(current))
				if (sameLineAsOp(completePos, op))
				{
					construct = op;
					return mlir::WalkResult::interrupt();
				}

			if (auto op = llvm::dyn_cast<mlir::rlc::ReturnTypeStatement>(current))
				if (sameLineAsOp(completePos, op))
				{
					construct = op;
					return mlir::WalkResult::interrupt();
				}

			return mlir::WalkResult::advance();
		});

		if (construct == nullptr)
			return mlir::failure();
		getTypes(list);

		return mlir::success();
	}

	mlir::LogicalResult getCompleteImport(
			const llvm::lsp::Position &completePos, llvm::lsp::CompletionList &list)
	{
		llvm::StringRef strRef(currentFileContent);
		auto copy = completePos;
		int i = 0;
		while (copy.line != 0)
		{
			while (size_t(i) != strRef.size() and strRef[i] != '\n')
				i++;
			if (size_t(i) != strRef.size() and strRef[i] != '\0')
				i++;
			copy.line -= 1;
		}

		strRef = strRef.drop_front(i);
		if (!strRef.starts_with("import "))
			return mlir::failure();

		llvm::StringRef line(strRef.begin(), copy.character);
		line.consume_front("import ");
		auto lastDot = line.rfind('.');
		if (lastDot == llvm::StringRef::npos)
			line = "";
		else
			line = line.drop_back(line.size() - lastDot);
		auto path = line.str();
		for (auto &c : path)
			if (c == '.')
				c = '/';

		for (auto &dir : lspContext->getSourceManager().getIncludeDirs())
		{
			auto fullPath = dir + "/" + path;
			llvm::SmallVector<char, 16> nativePath;
			llvm::sys::path::native(fullPath, nativePath);

			if (not llvm::sys::fs::exists(nativePath) or
					not llvm::sys::fs::is_directory(nativePath))
				continue;
			std::error_code ec;

			llvm::sys::fs::directory_iterator iterator(nativePath, ec);
			if (ec)
				continue;

			while (iterator != llvm::sys::fs::directory_iterator())
			{
				auto &entry = iterator->path();

				llvm::lsp::CompletionItem toReturn;
				toReturn.kind = llvm::lsp::CompletionItemKind::Module;
				if (entry.ends_with(".rl"))
					toReturn.label = llvm::sys::path::filename(entry).drop_back(3);
				else
					toReturn.label = llvm::sys::path::filename(entry);
				list.items.push_back(toReturn);
				iterator.increment(ec);
				if (ec)
					break;
			}
		}

		return mlir::success();
	}

	mlir::LogicalResult getCompleteEnum(
			const llvm::lsp::Position &completePos, llvm::lsp::CompletionList &list)
	{
		auto enumUse = getNearestEnumUse(completePos);
		if (enumUse == nullptr)
		{
			return mlir::failure();
		}

		for (auto enumDecl : module.getOps<mlir::rlc::EnumDeclarationOp>())
		{
			if (enumDecl.getName() != enumUse.getEnumName())
				continue;

			using KeyType = std::pair<std::string, const void *>;
			std::set<KeyType> alreadyEmitted;
			for (auto field :
					 enumDecl.getBody().getOps<mlir::rlc::EnumFieldDeclarationOp>())
			{
				llvm::lsp::CompletionItem item;
				item.label = field.getName();
				item.kind = llvm::lsp::CompletionItemKind::Function;
				item.insertTextFormat = llvm::lsp::InsertTextFormat::PlainText;
				list.items.push_back(item);
			}
		}
		return mlir::success();
	}

	mlir::LogicalResult getCompleteAccessMember(
			const llvm::lsp::Position &completePos, llvm::lsp::CompletionList &list)
	{
		auto *memberAccess = getNearestMemberAccess(completePos);
		if (memberAccess == nullptr)
		{
			return mlir::failure();
		}

		auto type = memberAccess->getOperand(0).getType();
		// the frame of an action function with an error has no members
		if (auto casted = mlir::dyn_cast<mlir::rlc::ClassType>(type);
				casted and casted.isInitialized())
		{
			for (auto field : casted.getMembers())
			{
				llvm::lsp::CompletionItem item;
				item.label = field.getName();
				item.kind = llvm::lsp::CompletionItemKind::Field;
				item.insertTextFormat = llvm::lsp::InsertTextFormat::PlainText;
				item.detail = prettyType(field.getType());
				list.items.push_back(item);
			}
		}

		// what its trait asks for is all that is known of a T
		if (auto parameter = mlir::dyn_cast<mlir::rlc::TemplateParameterType>(type);
				parameter and parameter.getTrait())
		{
			auto trait = parameter.getTrait();
			auto self = trait.getTemplateParameters().back();
			for (auto [name, asked] : llvm::zip(
							 trait.getRequestedFunctionNames(),
							 trait.getRequestedFunctionTypes()))
			{
				if (asked.getNumInputs() == 0 or asked.getInput(0) != self)
					continue;
				llvm::lsp::CompletionItem item;
				item.label = name.str();
				item.kind = llvm::lsp::CompletionItemKind::Function;
				item.insertTextFormat = llvm::lsp::InsertTextFormat::PlainText;
				mlir::AttrTypeReplacer replacer;
				replacer.addReplacement([&](mlir::Type t) -> std::optional<mlir::Type> {
					if (t != self)
						return std::nullopt;
					return type;
				});
				item.detail = prettyType(replacer.replace(asked));
				list.items.push_back(item);
			}
		}

		mlir::rlc::ValueTable table;
		mlir::rlc::OverloadResolver resolver(table);

		// the moves of a copy are those of its own action function
		auto frame = mlir::dyn_cast<mlir::rlc::ClassType>(type);
		bool isCopy = frame and mlir::rlc::isTemplateType(frame).failed();
		for (auto fun : module.getOps<mlir::rlc::FunctionOp>())
		{
			if (fun.getType().getNumInputs() == 0 or
					(isCopy and isMoveOfTemplate(fun)))
				continue;

			llvm::DenseMap<mlir::rlc::TemplateParameterType, mlir::Type>
					substitutions;
			if (resolver
							.deduceSubstitutions(
									memberAccess->getLoc(),
									substitutions,
									fun.getType().getInput(0),
									type)
							.succeeded() and
					(fun.getIsMemberFunction() or isMoveOfTemplate(fun)))
			{
				llvm::lsp::CompletionItem item;
				item.label = fun.getUnmangledName();
				item.kind = llvm::lsp::CompletionItemKind::Function;
				item.insertTextFormat = llvm::lsp::InsertTextFormat::PlainText;
				item.detail =
						prettyPrintFunctionTypeWithNameArgs(fun.getType(), fun.getInfo());
				list.items.push_back(item);
			}
		}

		for (auto fun : module.getOps<mlir::rlc::ActionFunction>())
		{
			if (fun.getMainActionType().getResult(0) != type)
				continue;

			using KeyType = std::pair<std::string, const void *>;
			std::set<KeyType> alreadyEmitted;
			fun.walk([&](mlir::rlc::ActionStatement statemet) {
				auto fType = mlir::FunctionType::get(
						fun.getContext(), statemet.getResultTypes(), {});
				KeyType key(statemet.getName().str(), fType.getAsOpaquePointer());
				if (alreadyEmitted.contains(key))
					return;

				alreadyEmitted.insert(key);
				llvm::lsp::CompletionItem item;
				item.label = statemet.getName();
				item.kind = llvm::lsp::CompletionItemKind::Function;
				item.insertTextFormat = llvm::lsp::InsertTextFormat::PlainText;
				item.detail =
						prettyPrintFunctionTypeWithNameArgs(fType, statemet.getInfo());
				list.items.push_back(item);
			});

			llvm::lsp::CompletionItem item;
			item.label = "is_done()";
			item.kind = llvm::lsp::CompletionItemKind::Function;
			item.insertTextFormat = llvm::lsp::InsertTextFormat::PlainText;
			item.detail = prettyType(fun.getIsDoneFunctionType());
			list.items.push_back(item);
		}
		return mlir::success();
	}

	template<template<class> class trait>
	mlir::Operation *getNearestOpWithTrait(const llvm::lsp::Position &defPos)
	{
		mlir::Operation *nearest = nullptr;
		int column = 0;
		walkWritten([&](mlir::Operation *op) {
			if (not op->hasTrait<trait>())
				return;
			mlir::Location loc = op->getLoc();
			auto pos = locToPos(loc);

			if (defPos.line != pos.line)
				return;

			auto castedBegin = mlir::cast<mlir::FileLineColLoc>(loc);
			if (path != castedBegin.getFilename())
				return;

			if (abs(defPos.character - pos.character) < abs(column - pos.character))
			{
				column = pos.character;
				nearest = op;
			}
		});
		return nearest;
	}

	mlir::Operation *findDeclarationOf(mlir::Type type)
	{
		if (auto casted = mlir::dyn_cast<mlir::rlc::ClassType>(type))
			for (auto classDecl : module.getOps<mlir::rlc::ClassDeclaration>())
			{
				if (classDecl.getName() == casted.getName())
					return classDecl;
			}

		return nullptr;
	}

	static void addLocation(
			mlir::Location location, std::vector<llvm::lsp::Location> &locations)
	{
		auto converted = locToLoc(location);
		if (converted)
			locations.push_back(*converted);
		else
			llvm::consumeError(converted.takeError());
	}

	// where something is declared. A map can be declared more than once, and each
	// time it gets more rules.
	llvm::SmallVector<mlir::Location> declarationsOf(mlir::Operation *op)
	{
		auto function = mlir::dyn_cast<mlir::rlc::CompileTimeFunctionOp>(op);
		if (not function)
			return { op->getLoc() };
		llvm::SmallVector<mlir::Location> locations;
		for (auto other : module.getOps<mlir::rlc::CompileTimeFunctionOp>())
		{
			if (other.getUnmangledName() != function.getUnmangledName())
				continue;
			if (auto range = other->getAttrOfType<mlir::rlc::SourceRangeAttr>(
							"map_name_range"))
				locations.push_back(range.getStart());
			else if (not other->hasAttr("map_row") and not other->hasAttr("map_extra"))
				locations.push_back(other.getLoc());
		}
		return locations;
	}

	void getLocationsOf(
			const llvm::lsp::Position &defPos,
			std::vector<llvm::lsp::Location> &locations)
	{
		if (auto *decl = namedAt(defPos))
		{
			for (auto location : declarationsOf(decl))
				addLocation(location, locations);
			return;
		}
		auto *nearestDecl =
				getNearestOpWithTrait<mlir::rlc::DefinitionUser::Trait>(defPos);
		if (nearestDecl == nullptr)
			return;

		auto casted = mlir::dyn_cast<mlir::rlc::DefinitionUser>(nearestDecl);
		if (not casted)
			return;

		// a function received as an argument
		if (auto call = mlir::dyn_cast<mlir::rlc::CallOp>(nearestDecl))
			if (auto argument = mlir::dyn_cast<mlir::BlockArgument>(call.getCallee()))
				addLocation(argument.getLoc(), locations);

		for (auto *op : casted.getUsedOperations())
		{
			auto action = mlir::dyn_cast<mlir::rlc::ActionFunction>(op);
			if (action and mlir::rlc::getActionInstance(action))
				op = mlir::rlc::getActionInstance(action);
			auto maybeLoc = locToLoc(op->getLoc());
			if (maybeLoc)
				locations.push_back(*maybeLoc);
			else
				llvm::consumeError(maybeLoc.takeError());
		}

		for (auto type : casted.getUsedTypes())
		{
			auto op = findDeclarationOf(type);
			if (not op)
				continue;
			auto maybeLoc = locToLoc(op->getLoc());
			if (maybeLoc)
				locations.push_back(*maybeLoc);
			else
				llvm::consumeError(maybeLoc.takeError());
		}
	}

	// the mentions of something, without its declaration: the functions made for
	// an enum say that their types are written there
	std::vector<TypeMention> mentionsOf(mlir::Operation *op)
	{
		auto found = getMentions().of(op);
		auto declaration = mlir::dyn_cast<mlir::rlc::TypeDeclarer>(op);
		if (not declaration or not declaration.getDeclarationLocation())
			return found;
		auto start = declaration.getDeclarationLocation()->getStart();
		llvm::erase_if(found, [&](const TypeMention &mention) {
			return mention.file == start.getFilename() and
						 mention.range.start == locToPos(start);
		});
		return found;
	}

	// The operations the calls to what op declares refer to.
	llvm::SmallVector<mlir::Operation *, 2> whatRepresents(mlir::Operation *op)
	{
		llvm::SmallVector<mlir::Operation *, 2> result{ op };
		if (auto instance = mlir::dyn_cast<mlir::rlc::ActionInstance>(op))
		{
			if (auto copy = mlir::rlc::getActionTemplateCopy(instance))
				result.push_back(copy);
			return result;
		}
		auto action = mlir::dyn_cast<mlir::rlc::ActionFunction>(op);
		if (action and mlir::rlc::getActionTemplate(action))
			for (auto function : module.getOps<mlir::rlc::FunctionOp>())
				if (function->hasAttr(mlir::rlc::actionTemplatePartAttr) and
						function.getUnmangledName() == action.getUnmangledName())
					result.push_back(function);
		return result;
	}

	void findReferencesOf(
			const llvm::lsp::Position &pos,
			std::vector<llvm::lsp::Location> &references)
	{
		auto *nearestDecl = getOperation(pos);
		if (nearestDecl == nullptr)
			return;
		for (const auto &mention : mentionsOf(nearestDecl))
			if (auto uri = llvm::lsp::URIForFile::fromFile(absolutePath(mention.file)))
				references.emplace_back(*uri, mention.range);
			else
				llvm::consumeError(uri.takeError());

		module.walk([&](mlir::rlc::MemberAccess access) {
			if (fieldOf(access) != nearestDecl)
				return;
			// the access is where its dot is
			addLocation(access.getLoc(), references);
			auto &range = references.back().range;
			range.start.character++;
			range.end.character = range.start.character + memberName(access).size();
		});
		for (auto *declaration : whatRepresents(nearestDecl))
			for (auto result : declaration->getResults())
				for (const auto &use : result.getUsers())
					addLocation(use->getLoc(), references);
		if (auto action = mlir::dyn_cast<mlir::rlc::ActionFunction>(nearestDecl);
				action and mlir::rlc::getActionTemplate(action))
			for (auto instance : module.getOps<mlir::rlc::ActionInstance>())
				if (auto range = instance.getTemplateLocation();
						range and instance.getTemplateName() == action.getUnmangledName())
				{
					addLocation(range->getStart(), references);
					references.back().range.end = locToPos(range->getEnd());
				}

		// instantiating a template copies what it contains
		llvm::sort(references);
		references.erase(
				std::unique(references.begin(), references.end()), references.end());
	}

	// the edits that rename the type under a position
	void rename(
			const llvm::lsp::Position &pos,
			llvm::StringRef newName,
			llvm::lsp::WorkspaceEdit &action)
	{
		auto declaration =
				mlir::dyn_cast_or_null<mlir::rlc::TypeDeclarer>(namedAt(pos));
		if (not declaration or not declaration.getDeclarationLocation())
			return;
		auto add = [&](llvm::StringRef file, llvm::lsp::Range range) {
			auto uri = llvm::lsp::URIForFile::fromFile(absolutePath(file));
			if (not uri)
			{
				llvm::consumeError(uri.takeError());
				return;
			}
			auto &edits = action.changes[uri->uri().str()];
			edits.emplace_back();
			edits.back().range = range;
			edits.back().newText = newName.str();
		};
		auto range = *declaration.getDeclarationLocation();
		add(range.getStart().getFilename(),
				{ locToPos(range.getStart()), locToPos(range.getEnd()) });
		for (const auto &mention : mentionsOf(declaration))
			add(mention.file, mention.range);
	}

	void loadFile(
			llvm::StringRef path, llvm::StringRef contents, LSPContext &lspContext)
	{
		llvm::SmallVector<std::string, 4> includes(lspContext.getIncludePaths());
		auto directory = llvm::sys::path::parent_path(path);
		includes.push_back(directory.str());
		::rlc::MultiFileParser parser(
				&context, includes, &lspContext.getSourceManager(), module);
		auto res = parser.parseFromBuffer(contents, path);
		findImports(parser);
		moveReturnsLast(module);

		if (!res)
		{
			auto error = llvm::handleErrors(
					res.takeError(),
					[&](const llvm::StringError &error) {
						diagnostics.emplace_back(
								error.getMessage(),
								mlir::FileLineColLoc::get(&context, "-", 1, 1),
								mlir::DiagnosticSeverity::Error);
					},
					[&](const ::rlc::RlcError &error) {
						diagnostics.emplace_back(
								error.getText(),
								error.getPosition(),
								mlir::DiagnosticSeverity::Error);
					});
			if (error)
			{
				diagnostics.emplace_back(
						"lsp: unkown llvm error",
						mlir::FileLineColLoc::get(&context, "-", 1, 1),
						mlir::DiagnosticSeverity::Error);
				llvm::consumeError(std::move(error));
			}
		}

		mlir::PassManager manager(&context);
		manager.addPass(mlir::rlc::createEmitEnumEntitiesPass());
		manager.addPass(mlir::rlc::createMemberFunctionsToRegularFunctionsPass());
		manager.addPass(mlir::rlc::createTypeCheckEntitiesPass());
		manager.addPass(mlir::rlc::createTypeCheckPass());
		manager.addPass(mlir::rlc::createValidateStorageQualifiersPass());
		auto typeCheckResult = manager.run(module);
		showErrorsOfOtherFiles();
	}

	// Finds which import of this file brings in each of the other files,
	// directly or through the files it imports. Type checking removes imports.
	void findImports(const ::rlc::MultiFileParser &parser)
	{
		llvm::StringMap<llvm::SmallVector<mlir::rlc::Import>> importsIn;
		for (auto import : module.getOps<mlir::rlc::Import>())
			importsIn[mlir::cast<mlir::FileLineColLoc>(import.getLoc()).getFilename()]
					.push_back(import);

		std::vector<std::pair<std::string, mlir::Location>> toVisit;
		auto visit = [&](llvm::StringRef file, auto locationOf) {
			for (auto import : importsIn.lookup(file))
				if (auto found =
								parser.getPathOf(::rlc::MultiFileParser::fileOf(import));
						not found.empty() and found != path and
						importOfFile.try_emplace(found, locationOf(import)).second)
					toVisit.emplace_back(found, locationOf(import));
		};
		// what is imported here goes before what is imported by others
		visit(path, [](mlir::rlc::Import import) { return import.getLoc(); });
		for (size_t i = 0; i != toVisit.size(); i++)
		{
			auto [file, location] = toVisit[i];
			visit(file, [&](mlir::rlc::Import) { return location; });
		}
	}

	// Editors show the errors of one file, and the line of another file could be
	// past the end of this one. They are shown where that file is imported.
	void showErrorsOfOtherFiles()
	{
		for (auto &diagnostic : diagnostics)
		{
			auto location =
					mlir::dyn_cast<mlir::FileLineColLoc>(diagnostic.location);
			if (not location)
				continue;
			auto import = importOfFile.find(location.getFilename());
			if (import == importOfFile.end())
				continue;
			diagnostic.text = location.getFilename().str() + ":" +
												std::to_string(location.getLine()) + ":" +
												std::to_string(location.getColumn()) + ": " +
												diagnostic.text;
			diagnostic.location = import->second;
		}
	}

	llvm::ArrayRef<mlir::rlc::lsp::Diagnostic> getDiagnostics() const
	{
		return diagnostics;
	}

	void clearDiagnostics() { diagnostics.clear(); }

	private:
	llvm::SmallVector<std::pair<llvm::lsp::Range, mlir::Operation *>>
			declarations;

	llvm::SmallVector<std::pair<llvm::lsp::Range, mlir::Operation *>>
			memberAcceses;

	llvm::SmallVector<std::pair<llvm::lsp::Range, mlir::Operation *>>
			functionAndActionFunctions;

	llvm::SmallVector<std::pair<llvm::lsp::Range, mlir::rlc::UncheckedEnumUse>>
			enumUses;

	llvm::SmallVector<mlir::rlc::lsp::Diagnostic> diagnostics;
	mlir::DialectRegistry Registry;
	mlir::MLIRContext context;
	std::string path;
	mlir::ScopedDiagnosticHandler diagnosticHandler;
	mlir::ModuleOp module;
	std::string currentFileContent;
	LSPContext *lspContext;
	std::unique_ptr<TypeMentions> mentions;
	llvm::StringMap<mlir::Location> importOfFile;
};

LSPModuleInfo::LSPModuleInfo(
		llvm::StringRef path,
		llvm::StringRef content,
		int64_t version,
		LSPContext &context)
		: impl(new LSPModuleInfoImpl(path, content, context)), version(version)
{
}

mlir::LogicalResult LSPModuleInfo::getCompleteFunction(
		const llvm::lsp::Position &completePos,
		llvm::lsp::CompletionList &list) const
{
	return impl->getCompleteFunction(completePos, list);
}

void LSPModuleInfo::getTypes(llvm::lsp::CompletionList &list) const
{
	impl->getTypes(list);
}

mlir::LogicalResult LSPModuleInfo::getCompleteAccessMember(
		const llvm::lsp::Position &completePos,
		llvm::lsp::CompletionList &list) const
{
	return impl->getCompleteAccessMember(completePos, list);
}

mlir::LogicalResult LSPModuleInfo::getCompleteEnum(
		const llvm::lsp::Position &completePos,
		llvm::lsp::CompletionList &list) const
{
	return impl->getCompleteEnum(completePos, list);
}

mlir::LogicalResult LSPModuleInfo::getCompleteType(
		const llvm::lsp::Position &completePos,
		llvm::lsp::CompletionList &list) const
{
	return impl->getCompleteType(completePos, list);
}

mlir::LogicalResult LSPModuleInfo::getCompleteImport(
		const llvm::lsp::Position &completePos,
		llvm::lsp::CompletionList &list) const
{
	return impl->getCompleteImport(completePos, list);
}

mlir::ModuleOp LSPModuleInfo::getModule() const { return impl->getModule(); }

void LSPModuleInfo::getLocationsOf(
		const llvm::lsp::Position &defPos,
		std::vector<llvm::lsp::Location> &locations) const
{
	impl->getLocationsOf(defPos, locations);
}

void LSPModuleInfo::rename(
		const llvm::lsp::Position &pos,
		llvm::StringRef newName,
		llvm::lsp::WorkspaceEdit &action) const
{
	impl->rename(pos, newName, action);
}

void LSPModuleInfo::findReferencesOf(
		const llvm::lsp::Position &pos,
		std::vector<llvm::lsp::Location> &references) const
{
	impl->findReferencesOf(pos, references);
}

llvm::ArrayRef<mlir::rlc::lsp::Diagnostic> LSPModuleInfo::getDiagnostics() const
{
	return impl->getDiagnostics();
}

void LSPModuleInfo::clearDiagnostics() { impl->clearDiagnostics(); }

LSPModuleInfo &LSPModuleInfo::operator=(LSPModuleInfo &&other)
{
	if (this == &other)
		return *this;

	delete impl;
	impl = other.impl;
	other.impl = nullptr;
	version = other.version;
	return *this;
}

LSPModuleInfo::~LSPModuleInfo() { delete impl; }

const LSPModuleInfo *RLCServer::getModuleFromUri(
		const llvm::lsp::URIForFile &uri)
{
	if (not fileToModule.contains(uri.uri()))
	{
		return nullptr;
	}
	return &fileToModule.at(uri.uri());
}

mlir::Operation *LSPModuleInfo::getOperation(
		const llvm::lsp::Position &pos, mlir::Type *result) const
{
	return impl->getOperation(pos, result);
}

static bool containsCompileTimeCall(mlir::Type type)
{
	bool found = false;
	type.walk([&](mlir::rlc::TypeCallType) { found = true; });
	return found;
}

static std::string hoverText(mlir::Operation *op)
{
	if (auto casted = llvm::dyn_cast<mlir::rlc::DeclarationStatement>(op))
	{
		auto text =
				(casted.getSymName() + ": " + writtenType(casted.getType()))
						.str();
		// show the call the user wrote, the type above is its result
		auto yield =
				mlir::cast<mlir::rlc::Yield>(casted.getBody().front().getTerminator());
		if (auto construct =
						yield.getArguments()[0].getDefiningOp<mlir::rlc::ConstructOp>())
			if (auto shugarized = construct.getShugarizedType();
					shugarized and containsCompileTimeCall(shugarized->getType()))
				text += " (written as " + writtenType(shugarized->getType()) +
								")";
		return text;
	}

	if (auto field = llvm::dyn_cast<mlir::rlc::ClassFieldDeclaration>(op))
		return (field.getDeclaration().getName() + ": " +
						writtenType(field.getDeclaration().getDeshugarizedType()))
				.str();

	if (auto cls = llvm::dyn_cast<mlir::rlc::ClassDeclaration>(op))
		return "cls " + mlir::rlc::prettyType(cls.getDeclaredType());

	if (auto instance = llvm::dyn_cast<mlir::rlc::ActionInstance>(op))
	{
		std::vector<std::string> arguments;
		for (auto argument : instance.getShugarizedTypes())
			arguments.push_back(writtenType(argument.getType()));
		return ("act " + instance.getName() + " -> " + instance.getFrameName() +
						" = " + instance.getTemplateName() + "<" +
						llvm::join(arguments, ", ") + ">")
				.str();
	}

	if (auto alias = llvm::dyn_cast<mlir::rlc::TypeAliasOp>(op))
		return ("using " + alias.getName() + " = " +
						writtenType(alias.getAliased()))
				.str();

	if (auto trait = llvm::dyn_cast<mlir::rlc::TraitDefinition>(op))
		return ("trait " + trait.getMetaType().getName()).str();

	if (auto global = llvm::dyn_cast<mlir::rlc::ConstantGlobalOp>(op))
		return ("const " + global.getName() + ": " + writtenType(global.getType()))
				.str();

	if (auto casted = llvm::dyn_cast<mlir::rlc::CompileTimeFunctionOp>(op))
	{
		if (casted->hasAttr("map_row") or casted->hasAttr("map_extra"))
			return ("map " + casted.getUnmangledName()).str();
		return ("compile time function " + casted.getUnmangledName() + ": " +
						mlir::rlc::prettyType(casted.getFunctionType()))
				.str();
	}

	if (auto casted = llvm::dyn_cast<mlir::rlc::FunctionOp>(op))
	{
		return (casted.getUnmangledName() + ": " +
						mlir::rlc::prettyType(casted.getType()))
				.str();
	}

	if (auto casted = llvm::dyn_cast<mlir::rlc::ActionFunction>(op))
	{
		return (casted.getUnmangledName() + ": " +
						mlir::rlc::prettyType(casted.getType()))
				.str();
	}

	if (auto casted = llvm::dyn_cast<mlir::rlc::ActionStatement>(op))
	{
		return casted.getName().str();
	}
	if (auto casted = llvm::dyn_cast<mlir::rlc::CallOp>(op))
	{
		// a function received as an argument has no declaration
		if (auto *function = casted.getCallee().getDefiningOp())
			return hoverText(function);
		return writtenType(casted.getCallee().getType());
	}
	if (auto casted = llvm::dyn_cast<mlir::rlc::TemplateInstantiationOp>(op))
	{
		return hoverText(casted.getInputTemplate().getDefiningOp());
	}

	return "lsp error: no known hover information for: " +
				 op->getName().getIdentifier().str();
}

std::optional<llvm::lsp::Hover> RLCServer::findHover(
		const llvm::lsp::URIForFile &uri, const llvm::lsp::Position &hoverPos)
{
	const auto *maybeInfo = getModuleFromUri(uri);
	auto toReturn = llvm::lsp::Hover(
			llvm::lsp::Range(llvm::lsp::Position(0, 0), llvm::lsp::Position(0, 0)));
	toReturn.contents.kind = llvm::lsp::MarkupKind::PlainText;
	if (maybeInfo == nullptr)
	{
		toReturn.contents.value = "no file!!!!";
		return toReturn;
	}

	mlir::Type result;
	mlir::Operation *op = maybeInfo->getOperation(hoverPos, &result);

	if (op == nullptr)
		return std::nullopt;

	toReturn.contents.value = hoverText(op);
	if (result)
		toReturn.contents.value += ", here " + writtenType(result);
	return toReturn;
}

void RLCServer::findDocumentSymbols(
		const llvm::lsp::URIForFile &uri,
		std::vector<llvm::lsp::DocumentSymbol> &symbols)
{
	// ToDo
}

void RLCServer::addOrUpdateDocument(
		const llvm::lsp::URIForFile &uri,
		llvm::StringRef contents,
		int64_t version,
		std::vector<llvm::lsp::Diagnostic> &diagnostics)
{
	if (fileToModule.contains(uri.uri()))
		fileToModule.erase(uri.uri());

	auto result = fileToModule.try_emplace(
			uri.uri(), LSPModuleInfo(uri.file(), contents, version, *context));

	for (const auto &diag : result.first->second.getDiagnostics())
		diagnostics.push_back(rlcDiagToLSPDiag(diag));
	result.first->second.clearDiagnostics();
}

llvm::lsp::CompletionList RLCServer::getCodeCompletion(
		const llvm::lsp::URIForFile &uri, const llvm::lsp::Position &completePos)
{
	const auto *maybeInfo = getModuleFromUri(uri);
	llvm::lsp::CompletionList list;

	if (maybeInfo == nullptr)
		return list;

	if (maybeInfo->getCompleteType(completePos, list).succeeded())
	{
		return list;
	}

	if (maybeInfo->getCompleteImport(completePos, list).succeeded())
	{
		return list;
	}

	if (maybeInfo->getCompleteEnum(completePos, list).succeeded())
	{
		return list;
	}

	if (maybeInfo->getCompleteAccessMember(completePos, list).succeeded())
	{
		return list;
	}

	if (maybeInfo->getCompleteFunction(completePos, list).succeeded())
	{
		return list;
	}

	// if we don't know what the user is typing, just provide types
	maybeInfo->getTypes(list);

	list.isIncomplete = true;

	return list;
}

std::optional<int64_t> RLCServer::removeDocument(
		const llvm::lsp::URIForFile &uri)
{
	if (fileToModule.contains(uri.uri()))
	{
		int64_t version = fileToModule.at(uri.uri()).getVersion();
		fileToModule.erase(uri.uri());
		return version;
	}

	return std::nullopt;
}

void RLCServer::getLocationsOf(
		const llvm::lsp::URIForFile &uri,
		const llvm::lsp::Position &defPos,
		std::vector<llvm::lsp::Location> &locations)
{
	const auto *maybeInfo = getModuleFromUri(uri);
	if (maybeInfo == nullptr)
		return;

	maybeInfo->getLocationsOf(defPos, locations);
}

void RLCServer::findReferencesOf(
		const llvm::lsp::URIForFile &uri,
		const llvm::lsp::Position &pos,
		std::vector<llvm::lsp::Location> &references)
{
	const auto *maybeInfo = getModuleFromUri(uri);
	if (maybeInfo == nullptr)
		return;

	maybeInfo->findReferencesOf(pos, references);
}

llvm::lsp::WorkspaceEdit RLCServer::rename(
		const llvm::lsp::URIForFile &uri,
		llvm::StringRef newName,
		llvm::lsp::Position position)
{
	llvm::lsp::WorkspaceEdit action;

	const auto *maybeInfo = getModuleFromUri(uri);
	if (maybeInfo == nullptr)
		return action;

	maybeInfo->rename(position, newName, action);
	return action;
}
