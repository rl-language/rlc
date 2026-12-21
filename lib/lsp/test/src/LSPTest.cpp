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

#include "gtest/gtest.h"
#include "rlc/lsp/LSP.hpp"

TEST(LSPTest, exampleTest) { EXPECT_EQ(5, 5); }

TEST(LSPTest, generatedActionInMap)
{
	using namespace mlir::rlc::lsp;
	LSPContext context;
	LSPModuleInfo file(
			"actions.rl",
			"cls<T> Handler:\n"
			"    T value\n"
			"map interaction:\n"
			"    Int -> Handler<GameMark>\n"
			"@classes\n"
			"act play() -> Game:\n"
			"    act mark(Int x)\n",
			1,
			context);
	llvm::lsp::Position cursor(3, 21);
	ASSERT_NE(file.getOperation(cursor), nullptr);
	std::vector<llvm::lsp::Location> locations;
	file.getLocationsOf(cursor, locations);
	ASSERT_EQ(locations.size(), 1u);
	EXPECT_EQ(locations.front().range.start.line, 6);
}

TEST(LSPTest, functionTemplateArgument)
{
	using namespace mlir::rlc::lsp;
	LSPContext context;
	LSPModuleInfo file(
			"callbacks.rl",
			"cls<Function F> Callback:\n"
			"    Bool unused\n"
			"fun pick(Int i):\n"
			"    return\n"
			"using Select = Callback<pick>\n"
			"map interaction:\n"
			"    Int -> Callback<pick>\n",
			1,
			context);
	for (auto cursor : { llvm::lsp::Position(4, 25), llvm::lsp::Position(6, 21) })
	{
		ASSERT_NE(file.getOperation(cursor), nullptr);
		std::vector<llvm::lsp::Location> locations;
		file.getLocationsOf(cursor, locations);
		ASSERT_EQ(locations.size(), 1u);
		EXPECT_EQ(locations.front().range.start.line, 2);
	}
}
