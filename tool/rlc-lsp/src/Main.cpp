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
#include "Annotated.hpp"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/LSP/Transport.h"
#include "rlc/lsp/LSP.hpp"
#include "rlc/lsp/LSPContext.hpp"
#include "rlc/lsp/LSPServer.hpp"

#define DEBUG_TYPE "rlc-lsp-server"

static llvm::cl::OptionCategory Category("rlc-lsp options");
static llvm::cl::opt<bool> UseSTDIO(
		"stdio",
		llvm::cl::desc("use standard input and output to communicate"),
		llvm::cl::init(true),
		llvm::cl::cat(Category));

static llvm::cl::opt<bool> DelimitedJSONStyle(
		"delimited-json-style",
		llvm::cl::desc("use delimited json style"),
		llvm::cl::init(false),
		llvm::cl::cat(Category));

static llvm::cl::opt<bool> PrettyPrint(
		"pretty",
		llvm::cl::desc("pretty print output"),
		llvm::cl::init(false),
		llvm::cl::cat(Category));

static llvm::cl::opt<std::string> IPC(
		"socket",
		llvm::cl::desc("socket to read and write to"),
		llvm::cl::init(""),
		llvm::cl::cat(Category));

static llvm::cl::list<std::string> IncludeDirs(
		"i", llvm::cl::desc("<include dirs>"), llvm::cl::cat(Category));

static llvm::cl::opt<std::string> Annotated(
		"annotated",
		llvm::cl::desc("print the answers to the requests written in the comments of "
									 "a program, to test the server"),
		llvm::cl::init(""),
		llvm::cl::cat(Category));

int main(int argc, char *argv[])
{
	using namespace mlir::rlc::lsp;
	llvm::cl::HideUnrelatedOptions(Category);
	llvm::cl::ParseCommandLineOptions(argc, argv);
	LSPContext context;
	llvm::InitLLVM X(argc, argv);
	auto pathToRlc = llvm::sys::fs::getMainExecutable(argv[0], (void *) &main);
	auto rlcDirectory =
			llvm::sys::path::parent_path(pathToRlc).str() + "/../lib/rlc/stdlib";
	context.addInclude(rlcDirectory);

	for (auto include : IncludeDirs)
		context.addInclude(include);

	std::string sent;
	llvm::raw_string_ostream sentStream(sent);
	llvm::lsp::JSONTransport transport(
			stdin,
			Annotated.empty() ? llvm::outs()
												: static_cast<llvm::raw_ostream &>(sentStream),
			DelimitedJSONStyle ? llvm::lsp::JSONStreamStyle::Delimited
												 : llvm::lsp::JSONStreamStyle::Standard,
			PrettyPrint);
	RLCServer server(context);
	llvm::lsp::MessageHandler handler(transport);
	LSPServer lsp(server, handler);

	if (not Annotated.empty())
		return mlir::failed(
				runAnnotatedRequests(handler, sent, Annotated, llvm::outs()));

	mlir::LogicalResult result = mlir::success();
	if (llvm::Error error = transport.run(handler))
	{
		llvm::lsp::Logger::error("Transport error: {0}", error);
		llvm::consumeError(std::move(error));
		result = mlir::failure();
	}
	else
	{
		result = mlir::success(lsp.isShuttingDown());
	}
	return result.succeeded() ? 0 : -1;
}
