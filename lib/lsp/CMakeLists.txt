rlcAddLibrary(lsp src/LSP.cpp src/LSPContext.cpp src/LSPServer.cpp src/Protocol.cpp src/TypeMentions.cpp)
target_link_libraries(lsp PUBLIC MLIRLspServerLib rlc::parser)

