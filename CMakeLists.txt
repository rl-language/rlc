cmake_minimum_required(VERSION 3.18)

# The libraries that ask for an older cmake select the C runtime of windows as
# the others do, instead of always the one in a dll.
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)

# Builds rlc-lsp for WebAssembly, to run it in web pages, and nothing else.
# Configure with emcmake, an LLVM built with emscripten and RLC_TBLGEN_EXE.
# build.py does all of it.
option(RLC_WASM_LSP "build only the language server, for WebAssembly" OFF)
set(RLC_TBLGEN_EXE "" CACHE FILEPATH "the rlc-tblgen of this machine, needed by RLC_WASM_LSP")

##############################
###        googletest      ###
##############################
SET(BUILD_GMOCK ON CACHE INTERNAL "")
SET(BUILD_GTEST ON CACHE INTERNAL "")
SET(INSTALL_GMOCK OFF CACHE INTERNAL "")
SET(INSTALL_GTEST OFF CACHE INTERNAL "")
SET(gmock_build_tests OFF CACHE INTERNAL "")
SET(gtest_build_samples OFF CACHE INTERNAL "")
SET(gtest_build_tests OFF CACHE INTERNAL "")
SET(gtest_disable_pthreads OFF CACHE INTERNAL "")
SET(gtest_hide_internal_symbols OFF CACHE INTERNAL "")
SET(gtest_force_shared_crt OFF CACHE INTERNAL "")
SET(GTEST_HAS_ABSL OFF CACHE INTERNAL "")
SET(GTEST_HAS_RTTI OFF CACHE INTERNAL "")
SET(GTEST_INTERNAL_HAS_ANY OFF CACHE INTERNAL "")
SET(GTEST_LINKED_AS_SHARED_LIBRARY OFF CACHE INTERNAL "")
SET(gtest_force_shared_crt ON CACHE INTERNAL "")

#set (CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -fno-omit-frame-pointer -fsanitize=undefined -fsanitize=memory -fsanitize-ignorelist=/home/massimo/Documents/example_rlc/rlc-infrastructure/rlc-debug/ignorelist.txt -fsanitize-recover=all")
#set (CMAKE_LINKER_FLAGS_DEBUG "${CMAKE_LINKER_FLAGS_DEBUG} -fno-omit-frame-pointer -fsanitize=undefined")
#set (CMAKE_CXX_FLAGS "-fsanitize=fuzzer-no-link -O0 -g")
#set (CMAKE_CXX_FLAGS "-g")
##############################
###        benchmarks      ###
##############################
SET(BENCHMARK_ENABLE_INSTALL OFF CACHE INTERNAL "")
SET(BENCHMARK_ENABLE_RELEASE OFF CACHE INTERNAL "")
SET(BENCHMARK_ENABLE_EXCEPTIONS OFF CACHE INTERNAL "")
SET(BENCHMARK_ENABLE_TESTING OFF CACHE INTERNAL "")
SET(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE INTERNAL "")
SET(BENCHMARK_BUILD_32_BITS OFF CACHE INTERNAL "")
SET(BENCHMARK_DOWNLOAD_DEPENDENCIES OFF CACHE INTERNAL "")
SET(BENCHMARK_ENABLE_DOXYGEN OFF CACHE INTERNAL "")
SET(BENCHMARK_ENABLE_ASSEMBLY_TESTS OFF CACHE INTERNAL "")
SET(BENCHMARK_ENABLE_LTO OFF CACHE INTERNAL "")
SET(BENCHMARK_ENABLE_LIBPFM OFF CACHE INTERNAL "")
SET(BENCHMARK_INSTALL_DOCS OFF CACHE INTERNAL "")
SET(BENCHMARK_USE_LIBCXX OFF CACHE INTERNAL "")
SET(BENCHMARK_FORCE_WERROR OFF CACHE INTERNAL "")
SET(BENCHMARK_ENABLE_WERROR ON CACHE INTERNAL "")
SET(BENCHMARK_USE_BUNDLED_GTEST CACHE INTERNAL "")


##############################
###        Project         ###
##############################

# the version of the python packages is the version of rlc
file(STRINGS python/setup.py RLC_VERSION_LINE REGEX "^version *=")
string(REGEX MATCH "[0-9]+(\\.[0-9]+)*" RLC_VERSION "${RLC_VERSION_LINE}")
project(rlc VERSION ${RLC_VERSION} LANGUAGES CXX C)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS python/setup.py)
enable_testing()
include("CPack")
include(CTest)
set(CMAKE_DEBUG_POSTFIX "-d")
set(CXX_STANDARD 20)

# Before any library, since on windows it selects the C runtime that LLVM uses,
# which must be the same in all of a program.
find_package(LLVM REQUIRED CONFIG)

if (NOT RLC_WASM_LSP)
add_subdirectory(googletest)
add_subdirectory(benchmark)
# clang 23 reports __COUNTER__ in benchmark.h as a C2y extension, which the
# benchmark library turns into an error through -pedantic-errors.
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag(-Wno-c2y-extensions RLC_HAS_WNO_C2Y_EXTENSIONS)
if (RLC_HAS_WNO_C2Y_EXTENSIONS)
	target_compile_options(benchmark PRIVATE -Wno-c2y-extensions)
	target_compile_options(benchmark_main PRIVATE -Wno-c2y-extensions)
endif()

if (WIN32)
	# warnings of the code of the benchmark library that is only compiled there
	target_compile_options(benchmark PRIVATE -Wno-switch -Wno-invalid-offsetof)
endif()
endif()

##############################
###        Globals         ###
##############################
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fno-exceptions")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fno-rtti")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Werror")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-unused-variable -Wno-unused-parameter -Wno-comment -Wno-unused-function -Wno-deprecated-this-capture -Wno-dangling-assignment-gsl")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-implicit-int-float-conversion -Wno-reserved-macro-identifier -Wno-c++98-compat -Wno-c++98-compat-pedantic -Wno-old-style-cast -Wno-sign-conversion -Wshadow-field-in-constructor -Wno-language-extension-token -Wno-deprecated-declarations -Wno-invalid-offsetof -Wno-unused-variable -Wno-unused-parameter -Wno-comment -Wno-unused-function -Wno-deprecated-this-capture -Wno-switch")

set(CMAKE_INSTALL_RPATH "$ORIGIN/../lib")
set(EXEEXT ${CMAKE_EXECUTABLE_SUFFIX})
set(LIBEXT ${CMAKE_STATIC_LIBRARY_SUFFIX})
set(SHAREDEXT ${CMAKE_SHARED_LIBRARY_SUFFIX})

set_tests_properties(${noArgsTests} PROPERTIES TIMEOUT 10)
include(macros.cmake)

if (NOT RLC_WASM_LSP)
	find_package(LLD REQUIRED CONFIG)
endif()
list(APPEND CMAKE_MODULE_PATH "${LLVM_CMAKE_DIR}")
include(AddLLVM)

if (NOT RLC_WASM_LSP)
	find_package(Clang REQUIRED CONFIG)
endif()

find_package(MLIR REQUIRED CONFIG)

# The LLVM of some distributions, such as those of apt.llvm.org and homebrew,
# is a shared library that the libraries of clang, lld and mlir use. Linking
# the static libraries of LLVM too would put its global variables in each
# program twice, so use the shared library in place of them. It does not have
# those of tablegen.
if (LLVM_LINK_LLVM_DYLIB)
	get_target_property(RLC_LLVM_DYLIB LLVM LOCATION)
	foreach(library ${LLVM_AVAILABLE_LIBS})
		if (TARGET ${library} AND NOT library MATCHES "TableGen")
			set_target_properties(${library} PROPERTIES
				IMPORTED_LOCATION ${RLC_LLVM_DYLIB}
				IMPORTED_LOCATION_RELEASE ${RLC_LLVM_DYLIB}
				INTERFACE_LINK_LIBRARIES LLVM)
		endif()
	endforeach()

	# Only the static libraries of mlir are used. Those of its tests, which it
	# lists among the dialects, link to the shared one.
	foreach(property MLIR_DIALECT_LIBS MLIR_TRANSLATION_LIBS)
		get_property(libraries GLOBAL PROPERTY ${property})
		list(FILTER libraries EXCLUDE REGEX "^MLIR.*Test")
		set_property(GLOBAL PROPERTY ${property} "${libraries}")
	endforeach()
endif()
set(EXEEXT ${CMAKE_EXECUTABLE_SUFFIX})

##############################
###       Subfolders       ###
##############################
if (RLC_WASM_LSP)
	if (NOT EMSCRIPTEN)
		message(FATAL_ERROR "RLC_WASM_LSP needs emscripten, configure with emcmake")
	endif()
	if (NOT EXISTS "${RLC_TBLGEN_EXE}")
		message(FATAL_ERROR "RLC_WASM_LSP needs RLC_TBLGEN_EXE, the path of an rlc-tblgen that runs on this machine")
	endif()
	add_executable(rlc-tblgen IMPORTED GLOBAL)
	set_target_properties(rlc-tblgen PROPERTIES IMPORTED_LOCATION "${RLC_TBLGEN_EXE}")
	add_subdirectory(lib/utils)
	add_subdirectory(lib/parser)
	add_subdirectory(lib/dialect)
	add_subdirectory(lib/lsp)
	add_subdirectory(tool/rlc-lsp-wasm)

	find_package(Python3 REQUIRED COMPONENTS Interpreter)
	add_custom_target(pip_package
		COMMAND ${CMAKE_COMMAND} -E env RLC_LSP_WASM_DIR=${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/rlc/wasm
			${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/packetize.py --any-platform
			--source-dir ${CMAKE_SOURCE_DIR}/tool/rlc-lsp-wasm/python --binary-dir ${CMAKE_BINARY_DIR}
		DEPENDS install)
	return()
endif()

add_subdirectory(lib)
add_subdirectory(tool)

##############################
###         Python         ###
##############################
find_package(Python3 REQUIRED COMPONENTS Interpreter Development.Module)
add_test(NAME pytest
COMMAND ${Python3_EXECUTABLE} -m pytest ${CMAKE_CURRENT_SOURCE_DIR}/python
)

if (WIN32 AND CMAKE_CROSSCOMPILING)
	set(package_env ${CMAKE_COMMAND} -E env RLC_PACKAGE_WINDOWS=1 RLC_INSTALL_DIR=${CMAKE_INSTALL_PREFIX})
	set(package_args --windows)
endif()
add_custom_target(pip_package
    COMMAND ${package_env} ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/packetize.py --source-dir ${CMAKE_CURRENT_SOURCE_DIR}/python --binary-dir ${CMAKE_CURRENT_BINARY_DIR} ${package_args}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/python
    DEPENDS install)



##############################
###       STDLIBDOC        ###
##############################
file(GLOB_RECURSE STDLIBFILES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/stdlib/*.rl")
# changes when a module is added or removed, so that the pages are written again
set(STDLIB_LIST "${CMAKE_BINARY_DIR}/stdlib_modules.txt")
file(CONFIGURE OUTPUT "${STDLIB_LIST}" CONTENT "${STDLIBFILES}")
set(STDLIB_DOC_DIR "${CMAKE_SOURCE_DIR}/docs/sphinx_doc/stdlib")
set(MD_FILES "${CMAKE_BINARY_DIR}/stdlib/modules.md")
foreach(RLFILE ${STDLIBFILES})
    file(RELATIVE_PATH REL_PATH "${CMAKE_SOURCE_DIR}" "${RLFILE}")
    string(REGEX REPLACE "[.]rl$" ".md" MD_FILE "${REL_PATH}")
    list(APPEND MD_FILES "${CMAKE_BINARY_DIR}/${MD_FILE}")
endforeach()

# The pages link each other, so they are written together.
add_custom_command(
    OUTPUT ${MD_FILES}
    COMMAND rlc-doc --library ${CMAKE_SOURCE_DIR}/stdlib -o ${CMAKE_BINARY_DIR}/stdlib
        --source-url=https://github.com/rl-language/rlc/blob/master/stdlib
    DEPENDS rlc-doc ${STDLIBFILES} ${STDLIB_LIST})

add_custom_target(stdlibdoc ALL DEPENDS ${MD_FILES})

# The pages of the site are copies of the generated ones. The test fails when
# they are not, and update_stdlibdoc copies them again.
set(STDLIB_DOC_SCRIPT ${CMAKE_COMMAND} -DGENERATED=${CMAKE_BINARY_DIR}/stdlib -DSTDLIB=${CMAKE_SOURCE_DIR}/stdlib -DPAGES=${STDLIB_DOC_DIR})
add_custom_target(update_stdlibdoc
    COMMAND ${STDLIB_DOC_SCRIPT} -DUPDATE=ON -P ${CMAKE_SOURCE_DIR}/docs/stdlib_pages.cmake
    DEPENDS stdlibdoc VERBATIM)
add_test(NAME stdlibdoc_is_up_to_date
    COMMAND ${STDLIB_DOC_SCRIPT} -P ${CMAKE_SOURCE_DIR}/docs/stdlib_pages.cmake)


##############################
###        DOXYGEN         ###
##############################
find_package(Doxygen)
if (DOXYGEN_FOUND)
    # set input and output files
    set(DOXYGEN_IN ${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile)
    set(DOXYGEN_OUT ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile)

    # request to configure the file
    configure_file(${DOXYGEN_IN} ${DOXYGEN_OUT} @ONLY)

    # note the option ALL which allows to build the docs together with the application
    add_custom_target(doc
        COMMAND ${DOXYGEN_EXECUTABLE} ${DOXYGEN_OUT}
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Generating API documentation with Doxygen"
        VERBATIM )
else (DOXYGEN_FOUND)
  message("Doxygen need to be installed to generate the doxygen documentation")
endif (DOXYGEN_FOUND)

##############################
###        COVERAGE        ###
##############################
if (${CMAKE_CXX_FLAGS} MATCHES ".*--coverage.*")
	find_program(LCOV NAMES lcov)
	find_program(GENHTML NAMES genhtml)

	add_custom_command(
		OUTPUT base.info
		COMMAND ${LCOV} --capture --initial --directory . --output-file ./base.info
		VERBATIM
		)

	add_custom_command(
		OUTPUT filtered.info
		COMMAND ${LCOV} --remove ./total.info "/usr/*" "*/googletest/*" "*/build/*" "*/benchmark/*" --output-file ./filtered.info
		DEPENDS total.info
		VERBATIM)

	add_custom_command(
		OUTPUT total.info
		COMMAND ${LCOV} --add-tracefile ./base.info --add-tracefile ./test.info --output-file ./total.info
		DEPENDS test.info base.info
		VERBATIM)

	add_custom_command(
		OUTPUT test.info
		COMMAND ${LCOV} --capture --directory . --output-file ./test.info
		VERBATIM)

	add_custom_target(genCoverage
		COMMAND ${GENHTML} ./filtered.info --output-directory ./Coverage
		DEPENDS filtered.info
		BYPRODUCTS ./Coverage
		WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
		COMMENT "Generate coverage"
		VERBATIM )

	add_custom_target(coverage COMMAND rm test.info filtered.info base.info total.info)
	add_dependencies(coverage genCoverage)
	add_dependencies(coverage test)
elseif(TRUE)
	add_custom_target(coverage
		COMMAND echo could not calculate coverage run cmake with -DCMAKE_CXX_FLAGS=--coverage
		WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
		COMMENT "Coverage not aviable"
		VERBATIM)
endif()


##############################
###         stdlib         ###
##############################
install(DIRECTORY ./stdlib DESTINATION ${CMAKE_INSTALL_LIBDIR}/rlc)

##############################
###     cmake config       ###
##############################
configure_package_config_file(
    rlcConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/rlcConfig.cmake
    INSTALL_DESTINATION share/rlc/cmake
)

# the package holds no libraries for the project that finds it, so it works
# for every architecture
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/rlcConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY AnyNewerVersion
    ARCH_INDEPENDENT
)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/rlcConfig.cmake
              ${CMAKE_CURRENT_BINARY_DIR}/rlcConfigVersion.cmake
        DESTINATION share/rlc/cmake)
