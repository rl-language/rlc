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
#include "rlc/lsp/LSPContext.hpp"

namespace mlir::rlc::lsp
{
	class LSPModuleInfoImpl;

	struct Diagnostic
	{
		std::string text;
		mlir::Location location;
		mlir::DiagnosticSeverity severity;
	};

	class LSPModuleInfo
	{
		public:
		explicit LSPModuleInfo(
				llvm::StringRef path,
				llvm::StringRef content,
				int64_t version,
				LSPContext &context);
		~LSPModuleInfo();

		LSPModuleInfo(const LSPModuleInfoImpl &other) = delete;
		LSPModuleInfo(LSPModuleInfo &&other): impl(other.impl)
		{
			other.impl = nullptr;
			version = other.version;
		}
		LSPModuleInfo &operator=(const LSPModuleInfoImpl &other) = delete;
		LSPModuleInfo &operator=(LSPModuleInfo &&other);

		mlir::ModuleOp getModule() const;
		// result is set to what a call to a map gives, if there is one there
		mlir::Operation *getOperation(
				const llvm::lsp::Position &pos, mlir::Type *result = nullptr) const;

		mlir::LogicalResult getCompleteType(
				const llvm::lsp::Position &completePos,
				llvm::lsp::CompletionList &list) const;

		mlir::LogicalResult getCompleteImport(
				const llvm::lsp::Position &completePos,
				llvm::lsp::CompletionList &list) const;

		mlir::LogicalResult getCompleteAccessMember(
				const llvm::lsp::Position &completePos,
				llvm::lsp::CompletionList &list) const;

		mlir::LogicalResult getCompleteEnum(
				const llvm::lsp::Position &completePos,
				llvm::lsp::CompletionList &list) const;

		mlir::LogicalResult getCompleteFunction(
				const llvm::lsp::Position &completePos,
				llvm::lsp::CompletionList &list) const;

		void getTypes(llvm::lsp::CompletionList &list) const;

		void getLocationsOf(
				const llvm::lsp::Position &defPos,
				std::vector<llvm::lsp::Location> &locations) const;

		void findReferencesOf(
				const llvm::lsp::Position &pos,
				std::vector<llvm::lsp::Location> &references) const;

		// adds to action the edits that rename the type at a position
		void rename(
				const llvm::lsp::Position &pos,
				llvm::StringRef newName,
				llvm::lsp::WorkspaceEdit &action) const;

		[[nodiscard]] int64_t getVersion() const { return version; }

		llvm::ArrayRef<mlir::rlc::lsp::Diagnostic> getDiagnostics() const;
		void clearDiagnostics();

		private:
		LSPModuleInfoImpl *impl;
		int64_t version;
	};

	class RLCServer
	{
		public:
		explicit RLCServer(LSPContext &context): context(&context) {}
		/// Add or update the document, with the provided `version`, at the given
		/// URI. Any diagnostics emitted for this document should be added to
		/// `diagnostics`.
		void addOrUpdateDocument(
				const llvm::lsp::URIForFile &uri,
				StringRef contents,
				int64_t version,
				std::vector<llvm::lsp::Diagnostic> &diagnostics);

		/// Remove the document with the given uri. Returns the version of the
		/// removed document, or std::nullopt if the uri did not have a
		/// corresponding document within the server.
		std::optional<int64_t> removeDocument(const llvm::lsp::URIForFile &uri);

		/// Return the locations of the object pointed at by the given position.
		void getLocationsOf(
				const llvm::lsp::URIForFile &uri,
				const llvm::lsp::Position &defPos,
				std::vector<llvm::lsp::Location> &locations);

		/// Find all references of the object pointed at by the given position.
		void findReferencesOf(
				const llvm::lsp::URIForFile &uri,
				const llvm::lsp::Position &pos,
				std::vector<llvm::lsp::Location> &references);

		/// Find all of the document symbols within the given file.
		void findDocumentSymbols(
				const llvm::lsp::URIForFile &uri,
				std::vector<llvm::lsp::DocumentSymbol> &symbols);

		/// Find a hover description for the given hover position, or std::nullopt
		/// if one couldn't be found.
		std::optional<llvm::lsp::Hover> findHover(
				const llvm::lsp::URIForFile &uri, const llvm::lsp::Position &hoverPos);

		/// Get the code completion list for the position within the given file.
		llvm::lsp::CompletionList getCodeCompletion(
				const llvm::lsp::URIForFile &uri,
				const llvm::lsp::Position &completePos);

		/// Get the set of code actions within the file.
		void getCodeActions(
				const llvm::lsp::URIForFile &uri,
				const llvm::lsp::Range &pos,
				const llvm::lsp::CodeActionContext &context,
				std::vector<llvm::lsp::CodeAction> &actions)
		{
		}

		llvm::lsp::WorkspaceEdit rename(
				const llvm::lsp::URIForFile &uri,
				llvm::StringRef newName,
				llvm::lsp::Position position);

		const LSPModuleInfo *getModuleFromUri(const llvm::lsp::URIForFile &uri);

		private:
		LSPContext *context;
		llvm::StringMap<LSPModuleInfo> fileToModule;
	};

}	 // namespace mlir::rlc::lsp
