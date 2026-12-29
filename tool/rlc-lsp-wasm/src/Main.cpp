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
// rlc-lsp for web pages. They have neither standard input nor threads that
// can wait for it, so each message is a call of a function.
#include <cstdlib>
#include <emscripten.h>
#include <memory>
#include <optional>
#include <string>

#include "llvm/Support/LSP/Transport.h"
#include "llvm/Support/raw_ostream.h"
#include "rlc/lsp/LSP.hpp"
#include "rlc/lsp/LSPContext.hpp"
#include "rlc/lsp/LSPServer.hpp"

EM_JS(void, rlc_lsp_on_message, (const char *text, size_t size), {
	if (Module['onMessage'])
		Module['onMessage'](UTF8ToString(text, size));
});

namespace
{
	// Holds the message that is being sent. The transport stops when it has read
	// it, and can run again.
	class OneMessage: public llvm::lsp::JSONTransportInput
	{
		public:
		std::optional<std::string> message;

		[[nodiscard]] bool hasError() const override { return false; }
		[[nodiscard]] bool isEndOfInput() const override { return !message; }
		llvm::LogicalResult readStandardMessage(std::string &json) override
		{
			json = std::move(*message);
			message.reset();
			return llvm::success();
		}
		llvm::LogicalResult readDelimitedMessage(std::string &json) override
		{
			return readStandardMessage(json);
		}
	};

	// Gives to JavaScript the messages that the transport writes, without the
	// header that precedes each of them.
	class ToJavaScript: public llvm::raw_ostream
	{
		public:
		ToJavaScript() { SetUnbuffered(); }

		private:
		std::string pending;

		void write_impl(const char *text, size_t size) override
		{
			constexpr llvm::StringLiteral length = "Content-Length: ";
			constexpr llvm::StringLiteral separator = "\r\n\r\n";
			pending.append(text, size);
			size_t header = pending.find(separator);
			if (header == std::string::npos)
				return;
			size_t start = header + separator.size();
			size_t expected =
					std::strtoul(pending.c_str() + length.size(), nullptr, 10);
			if (pending.size() < start + expected)
				return;
			rlc_lsp_on_message(pending.data() + start, expected);
			pending.clear();
		}
		[[nodiscard]] uint64_t current_pos() const override { return 0; }
	};

	struct Program
	{
		// owned by the transport
		OneMessage *input = new OneMessage;
		ToJavaScript output;
		mlir::rlc::lsp::LSPContext context;
		llvm::lsp::JSONTransport transport{
			std::unique_ptr<llvm::lsp::JSONTransportInput>(input), output
		};
		mlir::rlc::lsp::RLCServer server{ context };
		llvm::lsp::MessageHandler handler{ transport };
		mlir::rlc::lsp::LSPServer lsp{ server, handler };

		Program() { context.addInclude("/lib/rlc/stdlib"); }
	};

	Program &program()
	{
		// lives as long as the page
		static auto *program = new Program;
		return *program;
	}
}	 // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void rlc_lsp_add_include(const char *directory)
{
	program().context.addInclude(directory);
}

extern "C" EMSCRIPTEN_KEEPALIVE void rlc_lsp_send(const char *message)
{
	program().input->message = message;
	// The input always ends after a message, which the transport reports as an
	// error. Those of the message have been answered or logged.
	llvm::consumeError(program().transport.run(program().handler));
}
