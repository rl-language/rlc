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

#include <algorithm>
#include <set>

#include "llvm/Support/FileSystem.h"
#include "llvm/Support/SourceMgr.h"
#include "rlc/dialect/Operations.hpp"
#include "rlc/parser/Parser.hpp"
#include "rlc/utils/Error.hpp"

namespace rlc
{

	// Files that were already read. As in clang, a file is told by its identity
	// on the disk and not by its path, since a path can be written in many ways:
	// with / and \ on windows, or through a symbolic link.
	class LoadedFiles
	{
		public:
		// returns false if the file was already there
		bool insert(llvm::StringRef path)
		{
			llvm::sys::fs::UniqueID id;
			// the text of an editor may not be on the disk
			if (llvm::sys::fs::getUniqueID(path, id))
				return names.insert(path.str()).second;
			return ids.insert(id).second;
		}

		private:
		std::set<llvm::sys::fs::UniqueID> ids;
		std::set<std::string> names;
	};

	class MultiFileParser
	{
		public:
		MultiFileParser(
				mlir::MLIRContext* context,
				llvm::ArrayRef<std::string> includeDirs,
				llvm::SourceMgr* srcManager,
				mlir::ModuleOp module = nullptr,
				bool keepComments = false)
				: sourceManager(srcManager),
					context(context),
					module(module),
					keepComments(keepComments)
		{
			sourceManager->setIncludeDirs(includeDirs);
			if (module == nullptr)
				this->module =
						mlir::ModuleOp::create(mlir::UnknownLoc::get(context), "unknown");
		}

		llvm::Error parseOneFile(
				llvm::StringRef content,
				llvm::StringRef fileName,
				llvm::SmallVector<std::string>& fileToLoad)
		{
			Parser parser(context, content.str(), fileName.str(), keepComments);
			auto maybeAst = parser.system(module);
			for (auto file : parser.getImportedFiles())
			{
				fileToLoad.push_back(file);
			}
			if (not maybeAst)
				return maybeAst.takeError();
			return llvm::Error::success();
		}

		llvm::Expected<mlir::ModuleOp> parseFromBuffer(
				llvm::StringRef content, llvm::StringRef fileName)
		{
			mlir::IRRewriter rewriter(context);
			LoadedFiles alreadyLoaded;
			llvm::SmallVector<std::string> fileToLoad;

			alreadyLoaded.insert(fileName);
			if (llvm::Error error = parseOneFile(content, fileName, fileToLoad))
			{
				// if we fail to parse the first file, keep parsing the othe imported
				// files so we can autocompleate types
				if (llvm::Error error2 = recursiveParseFile(alreadyLoaded, fileToLoad))
					llvm::consumeError(std::move(error2));
				return std::move(error);
			}

			if (llvm::Error error = recursiveParseFile(alreadyLoaded, fileToLoad))
				return std::move(error);

			return module;
		}

		llvm::Error recursiveParseFile(
				LoadedFiles& alreadyLoaded,
				llvm::SmallVector<std::string>& fileToLoad)
		{
			mlir::IRRewriter rewriter(context);
			llvm::Error maybeError = llvm::Error::success();
			while (not fileToLoad.empty())
			{
				std::string current = fileToLoad.back();
				fileToLoad.pop_back();

				std::string AbslutePath;
				auto id =
						sourceManager->AddIncludeFile(current, llvm::SMLoc(), AbslutePath);
				// could not find the file. The others are still loaded, so that the
				// LSP knows what they declare
				if (id == 0)
				{
					if (!maybeError)
						maybeError = cannotFind(current);
					continue;
				}

				pathOfFile[current] = AbslutePath;
				if (not alreadyLoaded.insert(AbslutePath))
					continue;

				includedFiles.push_back(AbslutePath);

				if (auto error = parseOneFile(
								sourceManager->getMemoryBuffer(id)->getBuffer().str(),
								AbslutePath,
								fileToLoad))
				{
					// instead of stopping at the first error in a file
					// try parse them all, and return the first error
					// this way we allow the LSP to print any type from
					// any file, even if they contain errors
					if (maybeError)
						llvm::consumeError(std::move(error));
					else
						maybeError = std::move(error);
				}
			}
			return maybeError;
		}

		llvm::Expected<mlir::ModuleOp> parse(llvm::ArrayRef<std::string> fileNames)
		{
			mlir::IRRewriter rewriter(context);
			// files can be added to those that an earlier call has read
			LoadedFiles alreadyLoaded;
			for (const auto& file : includedFiles)
				alreadyLoaded.insert(file);
			llvm::SmallVector<std::string> fileToLoad(
					fileNames.begin(), fileNames.end());
			std::reverse(fileToLoad.begin(), fileToLoad.end());
			if (auto error = recursiveParseFile(alreadyLoaded, fileToLoad))
				return std::move(error);
			return module;
		}

		llvm::ArrayRef<std::string> getImportedFiles() const
		{
			return includedFiles;
		}

		// the path of a file as an import names it, such as ui/scene.rl. Empty if
		// it was not found.
		std::string getPathOf(llvm::StringRef file) const
		{
			return pathOfFile.lookup(file);
		}

		// the file that an import names
		static std::string fileOf(mlir::rlc::Import import)
		{
			auto file = import.getText().str();
			std::replace(file.begin(), file.end(), '.', '/');
			return file + ".rl";
		}

		private:
		llvm::Error cannotFind(const std::string& file)
		{
			auto text = "cannot find file " + file;
			for (auto import : module.getOps<mlir::rlc::Import>())
				if (fileOf(import) == file)
					return llvm::make_error<RlcError>(
							text,
							RlcErrorCategory::errorCode(RlcErrorCode::unknownReference),
							import.getLoc());
			return llvm::createStringError(llvm::inconvertibleErrorCode(), text);
		}

		llvm::StringMap<std::string> pathOfFile;
		llvm::SourceMgr* sourceManager;
		mlir::MLIRContext* context;
		mlir::ModuleOp module;
		llvm::SmallVector<std::string, 4> includedFiles;
		bool keepComments;
	};

}	 // namespace rlc
