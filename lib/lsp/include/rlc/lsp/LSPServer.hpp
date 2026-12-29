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

#include "llvm/Support/LSP/Transport.h"
#include "rlc/lsp/LSP.hpp"
#include "rlc/lsp/Protocol.hpp"

namespace mlir::rlc::lsp
{

	// Answers the messages of the language server protocol with a RLCServer,
	// however they are carried.
	class LSPServer
	{
		public:
		// registers the methods of the protocol in handler, which must not outlive
		// this object
		LSPServer(RLCServer &server, llvm::lsp::MessageHandler &handler);

		// true once the client has asked to shut down
		[[nodiscard]] bool isShuttingDown() const
		{
			return shutdownRequestReceived;
		}

		private:
		void onInitialize(
				const llvm::lsp::InitializeParams &params,
				llvm::lsp::Callback<llvm::json::Value> reply);
		void onInitialized(const llvm::lsp::InitializedParams &);
		void onGoToDefinition(
				const llvm::lsp::TextDocumentPositionParams &params,
				llvm::lsp::Callback<std::vector<llvm::lsp::Location>> reply);
		void onReference(
				const llvm::lsp::ReferenceParams &params,
				llvm::lsp::Callback<std::vector<llvm::lsp::Location>> reply);
		void onShutdown(
				const llvm::lsp::NoParams &, llvm::lsp::Callback<std::nullptr_t> reply);
		void onDocumentDidChange(
				const llvm::lsp::DidChangeTextDocumentParams &params);
		void onDocumentDidOpen(const llvm::lsp::DidOpenTextDocumentParams &params);
		void onDocumentDidClose(
				const llvm::lsp::DidCloseTextDocumentParams &params);
		void onCompletion(
				const llvm::lsp::CompletionParams &params,
				llvm::lsp::Callback<llvm::lsp::CompletionList> reply);
		void onRename(
				const mlir::rlc::lsp::RenameParams &params,
				llvm::lsp::Callback<llvm::json::Value> reply);
		void onCodeAction(
				const llvm::lsp::CodeActionParams &params,
				llvm::lsp::Callback<llvm::json::Value> reply);
		void onDocumentSymbol(
				const llvm::lsp::DocumentSymbolParams &params,
				llvm::lsp::Callback<std::vector<llvm::lsp::DocumentSymbol>> reply);
		void onHover(
				const llvm::lsp::TextDocumentPositionParams &params,
				llvm::lsp::Callback<std::optional<llvm::lsp::Hover>> reply);

		RLCServer *server;
		llvm::lsp::OutgoingNotification<llvm::lsp::PublishDiagnosticsParams>
				publishDiagnostics;
		bool shutdownRequestReceived = false;
	};
}	 // namespace mlir::rlc::lsp
