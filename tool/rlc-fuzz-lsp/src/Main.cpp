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
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "Edits.hpp"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/xxhash.h"
#include "rlc/lsp/LSP.hpp"
#include "rlc/lsp/LSPContext.hpp"

// Opens programs in the language server and sends it every request at some of
// their words, or at all of them. docs/sphinx_doc/building.md explains how to
// use it.

using namespace llvm;
using namespace mlir::rlc::lsp;

// libFuzzer leaves the options that start with two dashes to this program
static std::string StandardLibrary;
static bool Verbose = false;
static bool EveryWord = false;

// The libraries of LLVM are not compiled with the address sanitizer, which
// then reports errors that are not there.
extern "C" const char* __asan_default_options()
{
	return "detect_leaks=0:allow_user_poisoning=0:detect_container_overflow=0";
}

extern "C" int LLVMFuzzerInitialize(int* argc, char*** argv)
{
	static std::vector<char*> arguments(*argv, *argv + *argc);
	auto executable =
			sys::fs::getMainExecutable(arguments[0], (void*) &editProgram);
	StandardLibrary =
			(sys::path::parent_path(executable) + "/../lib/rlc/stdlib").str();

	for (StringRef argument : ArrayRef(arguments).drop_front())
	{
		if (argument.consume_front("--stdlib="))
			StandardLibrary = argument.str();
		else if (argument == "--verbose")
			Verbose = true;
		else if (argument == "--every-word")
			EveryWord = true;
		else if (argument.starts_with("--"))
		{
			errs() << "unknown option " << argument << "\n";
			exit(1);
		}
	}
	if (not sys::fs::is_directory(StandardLibrary))
	{
		errs() << "no standard library in " << StandardLibrary
					 << ", say where it is with --stdlib=\n";
		exit(1);
	}

	// Used unless the command line says otherwise. Programs are kept even when
	// they reach no new code, since the compiler may not be built to tell, and
	// used whole from the start.
	static char defaults[][32] = {
		"-keep_seed=1", "-len_control=0", "-timeout=30", "-detect_leaks=0"
	};
	size_t position = 1;
	for (char* option : defaults)
		arguments.insert(arguments.begin() + position++, option);
	*argc = arguments.size();
	arguments.push_back(nullptr);
	*argv = arguments.data();
	return 0;
}

extern "C" size_t LLVMFuzzerCustomMutator(
		uint8_t* data, size_t size, size_t maxSize, unsigned seed)
{
	auto edited = editProgram(StringRef((char*) data, size), seed);
	size = std::min(edited.size(), maxSize);
	memcpy(data, edited.data(), size);
	return size;
}

[[noreturn]] static void fail(const Twine& message)
{
	errs() << "rlc-fuzz-lsp: " << message << "\n";
	abort();
}

static void checkDiagnostics(ArrayRef<llvm::lsp::Diagnostic> diagnostics)
{
	// What MLIR says of a tree that was left half built. The requests read that
	// tree, so they can crash on it.
	constexpr StringLiteral broken[] = { "expect at least a terminator",
																			 "block with no terminator",
																			 "does not dominate" };
	for (const auto& diagnostic : diagnostics)
	{
		if (diagnostic.range.start.line < 0 or
				diagnostic.range.start.character < 0 or diagnostic.range.end.line < 0 or
				diagnostic.range.end.character < 0)
			fail("error without a position: " + diagnostic.message);

		for (StringRef text : broken)
			if (StringRef(diagnostic.message).contains(text))
				fail("the parser left an invalid tree: " + diagnostic.message);
	}
}

// where a word or a symbol starts or ends
static std::vector<llvm::lsp::Position> positionsOf(StringRef program)
{
	auto isWord = [](char c) { return isAlnum(c) or c == '_'; };
	std::vector<llvm::lsp::Position> positions;
	llvm::lsp::Position position(0, 0);
	char previous = '\n';
	for (char c : program)
	{
		if (not(isWord(previous) and isWord(c)) and
				not(isSpace(previous) and isSpace(c)))
			positions.push_back(position);
		position.character++;
		if (c == '\n')
			position = llvm::lsp::Position(position.line + 1, 0);
		previous = c;
	}
	positions.push_back(position);

	// Chosen by what the program says, so that a program that fails always does.
	constexpr size_t sampled = 24;
	if (not EveryWord and positions.size() > sampled)
	{
		std::minstd_rand random(xxh3_64bits(program));
		std::vector<llvm::lsp::Position> sample;
		std::sample(
				positions.begin(),
				positions.end(),
				std::back_inserter(sample),
				sampled,
				random);
		return sample;
	}
	return positions;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	StringRef program((const char*) data, size);
	LSPContext context;
	context.addInclude(StandardLibrary);
	RLCServer server(context);
	auto uri = cantFail(llvm::lsp::URIForFile::fromFile("/fuzzed.rl"));

	auto sending = [](StringRef request, llvm::lsp::Position position) {
		if (Verbose)
			errs() << position.line + 1 << ":" << position.character + 1 << " "
						 << request << "\n";
	};

	sending("open", {});
	std::vector<llvm::lsp::Diagnostic> diagnostics;
	server.addOrUpdateDocument(uri, program, 0, diagnostics);
	checkDiagnostics(diagnostics);

	sending("documentSymbol", {});
	std::vector<llvm::lsp::DocumentSymbol> symbols;
	server.findDocumentSymbols(uri, symbols);

	for (auto position : positionsOf(program))
	{
		std::vector<llvm::lsp::Location> locations;
		sending("completion", position);
		server.getCodeCompletion(uri, position);
		sending("hover", position);
		server.findHover(uri, position);
		sending("definition", position);
		server.getLocationsOf(uri, position, locations);
		sending("references", position);
		server.findReferencesOf(uri, position, locations);
		sending("rename", position);
		server.rename(uri, "renamed", position);
	}
	return 0;
}
