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
#include "rlc/lsp/LSPServer.hpp"

namespace mlir::rlc::lsp
{
	LSPServer::LSPServer(RLCServer &server, llvm::lsp::MessageHandler &handler)
			: server(&server)
	{
		handler.method("initialize", this, &LSPServer::onInitialize);
		handler.notification("initialized", this, &LSPServer::onInitialized);
		handler.method("shutdown", this, &LSPServer::onShutdown);
		handler.method("textDocument/codeAction", this, &LSPServer::onCodeAction);
		handler.method("textDocument/rename", this, &LSPServer::onRename);
		handler.method(
				"textDocument/documentSymbol", this, &LSPServer::onDocumentSymbol);
		handler.method("textDocument/hover", this, &LSPServer::onHover);

		// Document Changes
		handler.notification(
				"textDocument/didOpen", this, &LSPServer::onDocumentDidOpen);
		handler.notification(
				"textDocument/didClose", this, &LSPServer::onDocumentDidClose);
		handler.notification(
				"textDocument/didChange", this, &LSPServer::onDocumentDidChange);

		publishDiagnostics =
				handler.outgoingNotification<llvm::lsp::PublishDiagnosticsParams>(
						"textDocument/publishDiagnostics");
		handler.method("textDocument/completion", this, &LSPServer::onCompletion);

		handler.method("textDocument/references", this, &LSPServer::onReference);
		handler.method(
				"textDocument/definition", this, &LSPServer::onGoToDefinition);
	}

	void LSPServer::onInitialize(
			const llvm::lsp::InitializeParams &params,
			llvm::lsp::Callback<llvm::json::Value> reply)
	{
		// Send a response with the capabilities of this server.
		llvm::json::Object serverCaps{
			{ "textDocumentSync",
				llvm::json::Object{
						{ "openClose", true },
						{ "change", (int) llvm::lsp::TextDocumentSyncKind::Full },
						{ "save", true },
				} },
			{ "completionProvider",
				llvm::json::Object{
						{ "allCommitCharacters",
							{
									"\t",
									";",
									",",
									".",
									"=",
							} },
						{ "resolveProvider", false },
						{ "triggerCharacters", { ".", "{" } },
				} },
			{ "definitionProvider", true },
			{ "referencesProvider", true },
			{ "hoverProvider", true },
			{ "renameProvider", true },

			// For now we only support documenting symbols when the client
			// supports hierarchical symbols.
			{ "documentSymbolProvider",
				params.capabilities.hierarchicalDocumentSymbol },
		};

		// Per LSP, codeActionProvider can be either boolean or
		// CodeActionOptions. CodeActionOptions is only valid if the client
		// supports action literal via
		// textDocument.codeAction.codeActionLiteralSupport.
		serverCaps["codeActionProvider"] =
				params.capabilities.codeActionStructure
						? llvm::json::Object{ { "codeActionKinds",
																		{ llvm::lsp::CodeAction::kQuickFix,
																			llvm::lsp::CodeAction::kRefactor,
																			llvm::lsp::CodeAction::kInfo } } }
						: llvm::json::Value(true);

		llvm::json::Object result{
			{ { "serverInfo",
					llvm::json::Object{ { "name", "mlir-lsp-server" },
															{ "version", "0.0.0" } } },
				{ "capabilities", std::move(serverCaps) } }
		};
		reply(std::move(result));
	}

	void LSPServer::onInitialized(const llvm::lsp::InitializedParams &) {}

	void LSPServer::onGoToDefinition(
			const llvm::lsp::TextDocumentPositionParams &params,
			llvm::lsp::Callback<std::vector<llvm::lsp::Location>> reply)
	{
		std::vector<llvm::lsp::Location> locations;
		server->getLocationsOf(params.textDocument.uri, params.position, locations);
		reply(std::move(locations));
	}

	void LSPServer::onReference(
			const llvm::lsp::ReferenceParams &params,
			llvm::lsp::Callback<std::vector<llvm::lsp::Location>> reply)
	{
		std::vector<llvm::lsp::Location> locations;
		server->findReferencesOf(
				params.textDocument.uri, params.position, locations);
		reply(std::move(locations));
	}

	void LSPServer::onShutdown(
			const llvm::lsp::NoParams &, llvm::lsp::Callback<std::nullptr_t> reply)
	{
		shutdownRequestReceived = true;
		reply(nullptr);
	}

	void LSPServer::onDocumentDidChange(
			const llvm::lsp::DidChangeTextDocumentParams &params)
	{
		// TODO: We currently only support full document updates, we should
		// refactor to avoid this.
		if (params.contentChanges.size() != 1)
			return;
		llvm::lsp::PublishDiagnosticsParams diagParams(
				params.textDocument.uri, params.textDocument.version);
		server->addOrUpdateDocument(
				params.textDocument.uri,
				params.contentChanges.front().text,
				params.textDocument.version,
				diagParams.diagnostics);

		// Publish any recorded diagnostics.
		publishDiagnostics(diagParams);
	}

	void LSPServer::onDocumentDidOpen(
			const llvm::lsp::DidOpenTextDocumentParams &params)
	{
		llvm::lsp::PublishDiagnosticsParams diagParams(
				params.textDocument.uri, params.textDocument.version);
		server->addOrUpdateDocument(
				params.textDocument.uri,
				params.textDocument.text,
				params.textDocument.version,
				diagParams.diagnostics);

		// Publish any recorded diagnostics.
		publishDiagnostics(diagParams);
	}

	void LSPServer::onDocumentDidClose(
			const llvm::lsp::DidCloseTextDocumentParams &params)
	{
		std::optional<int64_t> version =
				server->removeDocument(params.textDocument.uri);
		if (!version)
			return;

		// Empty out the diagnostics shown for this document. This will clear out
		// anything currently displayed by the client for this document (e.g. in
		// the "Problems" pane of VSCode).
		publishDiagnostics(
				llvm::lsp::PublishDiagnosticsParams(params.textDocument.uri, *version));
	}

	void LSPServer::onCompletion(
			const llvm::lsp::CompletionParams &params,
			llvm::lsp::Callback<llvm::lsp::CompletionList> reply)
	{
		reply(server->getCodeCompletion(params.textDocument.uri, params.position));
	}

	void LSPServer::onRename(
			const mlir::rlc::lsp::RenameParams &params,
			llvm::lsp::Callback<llvm::json::Value> reply)
	{
		reply(server->rename(
				params.textDocument.uri, params.newName, params.position));
	}

	void LSPServer::onCodeAction(
			const llvm::lsp::CodeActionParams &params,
			llvm::lsp::Callback<llvm::json::Value> reply)
	{
		llvm::lsp::URIForFile uri = params.textDocument.uri;

		// Check whether a particular CodeActionKind is included in the
		// response.
		auto isKindAllowed = [only(params.context.only)](StringRef kind) {
			if (only.empty())
				return true;
			return llvm::any_of(only, [&](StringRef base) {
				return kind.consume_front(base) &&
							 (kind.empty() || kind.starts_with("."));
			});
		};

		// We provide a code action for fixes on the specified diagnostics.
		std::vector<llvm::lsp::CodeAction> actions;
		if (isKindAllowed(llvm::lsp::CodeAction::kQuickFix))
			server->getCodeActions(uri, params.range.start, params.context, actions);
		reply(std::move(actions));
	}

	void LSPServer::onDocumentSymbol(
			const llvm::lsp::DocumentSymbolParams &params,
			llvm::lsp::Callback<std::vector<llvm::lsp::DocumentSymbol>> reply)
	{
		std::vector<llvm::lsp::DocumentSymbol> symbols;
		server->findDocumentSymbols(params.textDocument.uri, symbols);
		reply(std::move(symbols));
	}

	void LSPServer::onHover(
			const llvm::lsp::TextDocumentPositionParams &params,
			llvm::lsp::Callback<std::optional<llvm::lsp::Hover>> reply)
	{
		reply(server->findHover(params.textDocument.uri, params.position));
	}
}	 // namespace mlir::rlc::lsp
