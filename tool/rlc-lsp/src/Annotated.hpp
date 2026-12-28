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
#pragma once
#include <string>

#include "llvm/Support/LSP/Transport.h"
#include "llvm/Support/raw_ostream.h"

namespace mlir::rlc::lsp
{
	// Opens the program at path, sends the requests written in its comments to
	// handler, and prints the answers. A request names a method of textDocument/
	// and points at the line above it. More requests, and comments for FileCheck,
	// can follow it:
	//
	//     let c : Circle
	//     #       ^ definition
	//     # CHECK: `cls Circle:`
	//     #       ^ rename newName=Disk
	//
	// What follows the method is added to the parameters. sent is where the
	// transport of handler writes. Positions are printed starting from 1, as in
	// the errors of the compiler.
	llvm::LogicalResult runAnnotatedRequests(
			llvm::lsp::MessageHandler& handler,
			std::string& sent,
			llvm::StringRef path,
			llvm::raw_ostream& OS);
}	 // namespace mlir::rlc::lsp
