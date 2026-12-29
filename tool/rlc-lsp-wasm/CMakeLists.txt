# Only built with RLC_WASM_LSP, see the CMakeLists.txt of the project.
include(GNUInstallDirs)

add_executable(rlc-lsp-wasm src/Main.cpp)
target_link_libraries(rlc-lsp-wasm PRIVATE rlc::lsp)
target_compile_features(rlc-lsp-wasm PRIVATE cxx_std_20)
set_target_properties(rlc-lsp-wasm PROPERTIES OUTPUT_NAME rlc-lsp DEBUG_POSTFIX "")

# The modules of the standard library are embedded in the program.
file(GLOB_RECURSE STDLIB_MODULES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/stdlib/*.rl")
set(API ${CMAKE_CURRENT_SOURCE_DIR}/src/api.js)
set_target_properties(rlc-lsp-wasm PROPERTIES LINK_DEPENDS "${STDLIB_MODULES};${API}")

target_link_options(rlc-lsp-wasm PRIVATE
	--no-entry
	"SHELL:--embed-file ${CMAKE_SOURCE_DIR}/stdlib@/lib/rlc/stdlib"
	"SHELL:--post-js ${API}"
	-sMODULARIZE
	-sEXPORT_NAME=rlcLsp
	-sENVIRONMENT=web,worker,node
	-sEXPORTED_RUNTIME_METHODS=FS,ccall
	-sALLOW_MEMORY_GROWTH
	-sMAXIMUM_MEMORY=2GB
	# the type checker is recursive, the default is 64KB
	-sSTACK_SIZE=8MB)

install(FILES $<TARGET_FILE_DIR:rlc-lsp-wasm>/rlc-lsp.js $<TARGET_FILE_DIR:rlc-lsp-wasm>/rlc-lsp.wasm
	DESTINATION ${CMAKE_INSTALL_LIBDIR}/rlc/wasm)

# node, which emscripten brings along
add_test(NAME rlc-lsp-wasm
	COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} ${CMAKE_CURRENT_SOURCE_DIR}/test/protocol.cjs $<TARGET_FILE:rlc-lsp-wasm>)
