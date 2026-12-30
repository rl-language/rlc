##############################
###       InstallMacro     ###
##############################
macro(rlcInstall target)

include(GNUInstallDirs)
# the libraries of a WebAssembly build are only used by rlc-lsp-wasm
if (NOT RLC_WASM_LSP)
INSTALL(TARGETS ${target} EXPORT ${target}Targets
	LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
	ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
	RUNTIME DESTINATION bin
	INCLUDES DESTINATION include)

INSTALL(EXPORT ${target}Targets DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${CMAKE_PROJECT_NAME}
	FILE ${target}Targets.cmake
	NAMESPACE rlc::)

include(CMakePackageConfigHelpers)
write_basic_package_version_file(${target}ConfigVersion.cmake
	VERSION ${example_VERSION}
	COMPATIBILITY SameMajorVersion)

INSTALL(FILES ${target}Config.cmake ${CMAKE_CURRENT_BINARY_DIR}/${target}ConfigVersion.cmake
	DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${CMAKE_PROJECT_NAME})

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
endif()

endmacro(rlcInstall)

##############################
###    addLibraryMacro     ###
##############################
macro(rlcAddLibrary target)
add_library(${target} ${ARGN})

add_library(rlc::${target} ALIAS ${target})

target_include_directories(${target}
	PRIVATE 
		src 
		$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/src>
	PUBLIC 
	$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
	$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
	$<INSTALL_INTERFACE:include>
	${LLVM_INCLUDE_DIRS}
	${MLIR_INCLUDE_DIRS}
		)

target_compile_features(${target} PUBLIC cxx_std_20)
target_compile_definitions(${target} PUBLIC ${LLVM_DEFINITIONS})

rlcInstall(${target})

if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test AND NOT RLC_WASM_LSP)
	add_subdirectory(test)
endif()


if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/benchmark AND NOT RLC_WASM_LSP)
	add_subdirectory(benchmark)
endif()
	

endmacro(rlcAddLibrary)


##############################
###   rlcAddLitTestMacro   ###
##############################
macro(rlcAddLitTest target)
   find_program(LIT NAMES "lit")

   configure_lit_site_cfg(
     ${CMAKE_CURRENT_SOURCE_DIR}/lit.site.cfg.py.in
     ${CMAKE_CURRENT_BINARY_DIR}/lit.site.cfg.py
     MAIN_CONFIG
     ${CMAKE_CURRENT_SOURCE_DIR}/lit.cfg.py)

   set(${target}_lit_dependencies
     rlc
     rlc-opt
     rlc-lsp)

   add_test(
     NAME lit-${target}
     COMMAND ${LIT} ${CMAKE_CURRENT_BINARY_DIR} 
   )

   set_tests_properties(lit-${target} PROPERTIES DEPENDS "${${target}_lit_dependencies}")

endMacro(rlcAddLitTest)

##############################
###    rlcAddTestMacro     ###
##############################
macro(rlcAddTest target)
	include(GoogleTest)

	add_executable(${target}Test ${ARGN})
	add_executable(rlc::${target}Test ALIAS ${target}Test) 
	target_link_libraries(${target}Test PRIVATE gtest gtest_main ${target})
	target_include_directories(${target}Test PUBLIC include PRIVATE src)
	target_compile_features(${target}Test PUBLIC cxx_std_20)

	gtest_add_tests(TARGET     ${target}Test
					TEST_SUFFIX .noArgs
					TEST_LIST   noArgsTests
	)

    if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/lit.site.cfg.py.in)
        rlcAddLitTest(${target})
    endif()

endmacro(rlcAddTest)

##############################
###  rlcAddToolMacro  ###
##############################
macro(rlcAddTool target)

	add_executable(${target} src/Main.cpp)
	add_executable(rlc::${target} ALIAS ${target})

	target_link_libraries(${target} PUBLIC ${ARGN})
	target_compile_features(${target} PUBLIC cxx_std_20)

	include(GNUInstallDirs)
	INSTALL(TARGETS ${target} RUNTIME DESTINATION bin)

	if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test)
		add_subdirectory(test)
	endif()
	

endMacro(rlcAddTool)

##############################
###   rlcLinkFuzzerMacro   ###
##############################
macro(rlcLinkFuzzer target)
	target_link_options(${target} PUBLIC -fsanitize=fuzzer)

	# On macOS libFuzzer is built with the headers of the libc++ of LLVM, and
	# uses symbols that the older libc++ of the system may not have. Link the
	# one installed with LLVM instead.
	if (APPLE)
		find_library(RLC_LLVM_LIBCXX NAMES c++ PATHS ${LLVM_LIBRARY_DIR} NO_DEFAULT_PATH)
		if (RLC_LLVM_LIBCXX)
			target_link_options(${target} PUBLIC "-L${LLVM_LIBRARY_DIR}" "-Wl,-rpath,${LLVM_LIBRARY_DIR}")
		else()
			message(WARNING "no libc++ in ${LLVM_LIBRARY_DIR}, ${target} may fail to link")
		endif()
	endif()
endmacro(rlcLinkFuzzer)

##############################
###  rlcAddToolBench  ###
##############################
macro(rlcAddBenchmark target)
	ADD_EXECUTABLE(${target}Benchmark src/${target}Benchmark.cpp) 
	ADD_EXECUTABLE(rlc::${target}Benchmark ALIAS ${target}Benchmark)

	TARGET_LINK_LIBRARIES(${target}Benchmark PRIVATE benchmark::benchmark)
	TARGET_LINK_LIBRARIES(${target}Benchmark PRIVATE ${ARGN})
	TARGET_INCLUDE_DIRECTORIES(${target}Benchmark PUBLIC include PRIVATE src)
	TARGET_COMPILE_FEATURES(${target}Benchmark PUBLIC cxx_std_20)
	# rlc emits code that is not position independent unless asked for a shared
	# library, and it links its own executables with -no-pie. Do the same here,
	# since compilers that build position independent executables by default
	# would reject the objects it emits. Neither windows nor macOS has the flag.
	if (NOT WIN32 AND NOT APPLE)
		TARGET_LINK_OPTIONS(${target}Benchmark PRIVATE -no-pie)
	endif()

	INSTALL(TARGETS ${target}Benchmark 
	RUNTIME DESTINATION bechmark)
endMacro(rlcAddBenchmark)


##############################
###  createRuntimeLibMacro ###
##############################
function(rlcRuntime target)
cmake_parse_arguments(RUNTIME "" "" "MERGE" ${ARGN})
# the source comes first, before the other options of the compiler
list(GET RUNTIME_UNPARSED_ARGUMENTS 0 RUNTIME_SRC)
set (RUNTIME_LIB ${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}${target}${CMAKE_STATIC_LIBRARY_SUFFIX})
if (WIN32)
    # position independent code is not an option on windows. The C runtime is
    # merged in the archive, do not ask the linker for another one.
    set(RUNTIME_FLAGS -fms-runtime-lib=static -fms-omit-default-lib)
    # lib unpacks the libraries it is given, ar would nest them
    set(RUNTIME_ARCHIVE ${RLC_LIB_TOOL} /NOLOGO /OUT:${RUNTIME_LIB} ${target}.o ${RUNTIME_MERGE})
else()
    set(RUNTIME_FLAGS -fPIC)
    if (APPLE AND CMAKE_OSX_DEPLOYMENT_TARGET)
        list(APPEND RUNTIME_FLAGS -mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET})
    endif()
    set(RUNTIME_ARCHIVE ${CMAKE_AR} rcs ${RUNTIME_LIB} ${target}.o)
endif()
# 2. Custom build rule – you decide exactly how clang is invoked
add_custom_command(
    OUTPUT ${RUNTIME_LIB}
    BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/${target}.o
    # compile
    COMMAND ${CMAKE_C_COMPILER} -std=c11 -O3 -c ${RUNTIME_UNPARSED_ARGUMENTS} -o ${target}.o -I ${CMAKE_CURRENT_SOURCE_DIR}/include ${RUNTIME_FLAGS}
    # archive
    COMMAND ${RUNTIME_ARCHIVE}
    DEPENDS ${RUNTIME_SRC}
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    COMMENT "Building rlc runtime with clang"
    VERBATIM
)

# 3. Helper target that owns the command above
add_custom_target(build_rlc_${target}_runtime ALL DEPENDS ${RUNTIME_LIB})

# 4. Expose the file as a *real* CMake library target
add_library(rlc_${target}_runtime STATIC IMPORTED GLOBAL)
add_library(rlc::${target} ALIAS rlc_${target}_runtime)         # convenient namespace alias

set_target_properties(rlc_${target}_runtime PROPERTIES
    IMPORTED_LOCATION           ${RUNTIME_LIB}
    INTERFACE_INCLUDE_DIRECTORIES
                                ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Ensure the archive is actually built before anyone links to it
add_dependencies(rlc_${target}_runtime build_rlc_${target}_runtime)

# 5. Install like any other normal target
install(FILES ${RUNTIME_LIB}
        DESTINATION ${CMAKE_INSTALL_LIBDIR})

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/
        DESTINATION include)

# 6. The same code without the merged libraries, for the programs that cmake
# links, which already have a C runtime
if (WIN32)
    set(OBJECT ${CMAKE_CURRENT_BINARY_DIR}/${target}.o)
    add_library(rlc_${target}_object INTERFACE)
    target_link_libraries(rlc_${target}_object INTERFACE ${OBJECT})
    add_dependencies(rlc_${target}_object build_rlc_${target}_runtime)
    add_library(rlc::${target}_object ALIAS rlc_${target}_object)
else()
    add_library(rlc::${target}_object ALIAS rlc_${target}_runtime)
endif()
endfunction(rlcRuntime)
