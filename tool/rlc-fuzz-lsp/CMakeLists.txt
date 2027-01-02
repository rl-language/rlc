IF (NOT WIN32)
rlcAddTool(rlc-fuzz-lsp rlc::lsp)
target_sources(rlc-fuzz-lsp PRIVATE src/Edits.cpp)
rlcLinkFuzzer(rlc-fuzz-lsp)

# The same edits of the same programs each time. New programs are written in the
# first directory.
set(fuzzed ${CMAKE_CURRENT_BINARY_DIR}/fuzzed)
file(MAKE_DIRECTORY ${fuzzed})
add_test(NAME fuzz-lsp COMMAND rlc-fuzz-lsp
	--stdlib=${CMAKE_SOURCE_DIR}/stdlib -seed=1 -runs=5000
	${fuzzed} ${CMAKE_SOURCE_DIR}/tool/rlc/test/lsp)
ENDIF()
