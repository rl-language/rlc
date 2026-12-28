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
#include "Annotated.hpp"

#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Path.h"

using namespace llvm;

namespace
{
	// the request written in a line, or nothing
	StringRef requestOf(StringRef line)
	{
		line = line.trim();
		if (not line.consume_front("#"))
			return "";
		line = line.ltrim();
		return line.consume_front("^") ? line.ltrim() : "";
	}

	// Prints answers by the fields they have, and not by the request they
	// answer, so that new requests do not need anything here.
	class AnswerPrinter
	{
		public:
		AnswerPrinter(StringRef document, ArrayRef<StringRef> lines, raw_ostream& OS)
				: document(document), lines(lines), OS(OS)
		{
		}

		void answer(const json::Value& value)
		{
			if (isEmpty(value))
				OS << "  none\n";
			else if (not print(value, document))
				OS << "  " << value << "\n";
		}

		// returns false if nothing in the value is known. file is the one
		// positions refer to, when the value does not say it.
		bool print(const json::Value& value, StringRef file)
		{
			bool known = false;
			if (const auto* array = value.getAsArray())
				for (const auto& element : *array)
					known |= print(element, file);

			const auto* object = value.getAsObject();
			if (object == nullptr)
				return known;
			if (auto uri = object->getString("uri"))
				file = *uri;

			SmallVector<std::string> parts;
			// hovers say the range they are about, and it is not of interest
			if (const auto* contents = object->getObject("contents"))
				parts.push_back(contents->getString("value").value_or("").str());
			else if (const auto* range = object->getObject("range"))
				parts.push_back(printRange(*range, file));
			if (auto severity = object->getInteger("severity"))
				parts.push_back(
						*severity == 1		 ? "error:"
						: *severity == 2 ? "warning:"
						: *severity == 3 ? "note:"
														 : "remark:");
			for (const auto* name : { "label", "detail", "message", "newText" })
				if (auto text = object->getString(name))
					parts.push_back(
							StringRef(name) == "newText" ? ("-> `" + *text + "`").str()
																					 : text->str());
			if (not parts.empty())
			{
				OS << "  " << join(parts, " ") << "\n";
				return true;
			}

			// edits are grouped by file. The order of objects is not deterministic
			SmallVector<StringRef> keys;
			for (const auto& entry : *object)
				keys.push_back(entry.first);
			sort(keys);
			for (auto key : keys)
				known |= print(*object->get(key), key.contains('/') ? key : file);
			return known;
		}

		private:
		static bool isEmpty(const json::Value& value)
		{
			if (const auto* array = value.getAsArray())
				return array->empty();
			if (const auto* object = value.getAsObject())
				return all_of(
						*object, [](const auto& entry) { return isEmpty(entry.second); });
			return value.getAsNull().has_value() or value.getAsBoolean() == false;
		}

		// line:column and the text there, or the whole line when the range is
		// only a position
		std::string printRange(const json::Object& range, StringRef file)
		{
			auto get = [&](StringRef end, StringRef name) -> int64_t {
				const auto* position = range.getObject(end);
				return position ? position->getInteger(name).value_or(0) : 0;
			};
			auto line = get("start", "line");
			auto start = get("start", "character");
			auto name = sys::path::filename(file);
			bool isDocument = name == sys::path::filename(document);
			std::string out = isDocument ? "" : (name + ":").str();
			out += std::to_string(line + 1) + ":" + std::to_string(start + 1);
			if (not isDocument or line < 0 or line >= int64_t(lines.size()))
				return out;
			auto text = lines[line].trim();
			if (get("end", "line") == line and get("end", "character") > start + 1)
				text = lines[line].slice(start, get("end", "character"));
			return out + " `" + text.str() + "`";
		}

		StringRef document;
		ArrayRef<StringRef> lines;
		raw_ostream& OS;
	};
}	 // namespace

llvm::LogicalResult mlir::rlc::lsp::runAnnotatedRequests(
		llvm::lsp::MessageHandler& handler,
		std::string& sent,
		StringRef path,
		raw_ostream& OS)
{
	auto buffer = MemoryBuffer::getFile(path, /*IsText=*/true);
	SmallString<128> absolute(path);
	if (not buffer or sys::fs::make_absolute(absolute))
	{
		errs() << "cannot read " << path << "\n";
		return failure();
	}
	auto uri = llvm::lsp::URIForFile::fromFile(absolute);
	if (not uri)
	{
		errs() << toString(uri.takeError()) << "\n";
		return failure();
	}

	SmallVector<StringRef> lines;
	(*buffer)->getBuffer().split(lines, '\n');
	for (auto& line : lines)
		line = line.rtrim('\r');
	AnswerPrinter printer(uri->uri(), lines, OS);

	// the message the handler has just sent, without its header
	auto takeAnswer = [&]() -> LogicalResult {
		auto message = json::parse(StringRef(sent).split("\r\n\r\n").second);
		sent.clear();
		if (not message)
		{
			errs() << toString(message.takeError()) << "\n";
			return failure();
		}
		const auto& object = *message->getAsObject();
		if (const auto* error = object.get("error"))
			printer.answer(*error);
		else if (const auto* result = object.get("result"))
			printer.answer(*result);
		else if (const auto* diagnostics = object.getObject("params"))
			printer.print(*diagnostics->get("diagnostics"), uri->uri());
		return success();
	};

	// Requests are not part of the program, nor are the comments that follow
	// them, which are what FileCheck looks for. The parser does not accept
	// comments everywhere, such as right after the header of a class.
	SmallVector<bool> isRequest;
	std::string text;
	for (auto line : lines)
	{
		bool isComment = line.ltrim().starts_with("#");
		isRequest.push_back(
				not requestOf(line).empty() or
				(isComment and not isRequest.empty() and isRequest.back()));
		text += (isRequest.back() ? "" : line.str()) + "\n";
	}
	handler.onNotify(
			"textDocument/didOpen",
			json::Object{ { "textDocument",
											json::Object{ { "uri", uri->uri() },
																		{ "languageId", "rulebook" },
																		{ "version", 1 },
																		{ "text", text } } } });
	OS << "diagnostics\n";
	if (takeAnswer().failed())
		return failure();

	int64_t target = 0;
	for (auto [index, line] : enumerate(lines))
	{
		auto request = requestOf(line);
		if (not isRequest[index])
			target = index;
		if (request.empty())
			continue;
		int64_t column = line.find('^');
		OS << target + 1 << ":" << column + 1 << " " << request << "\n";

		SmallVector<StringRef> words;
		request.split(words, ' ', -1, /*KeepEmpty=*/false);
		// every request gets all of these, and ignores what it does not use
		json::Object parameters{
			{ "textDocument", json::Object{ { "uri", uri->uri() } } },
			{ "position",
				json::Object{ { "line", target }, { "character", column } } },
			{ "context",
				json::Object{ { "includeDeclaration", true }, { "triggerKind", 1 } } }
		};
		for (auto argument : drop_begin(words))
		{
			auto [name, value] = argument.split('=');
			parameters[name] = value;
		}
		handler.onCall(
				("textDocument/" + words.front()).str(),
				std::move(parameters),
				int64_t(index));
		if (takeAnswer().failed())
			return failure();
	}
	return success();
}
