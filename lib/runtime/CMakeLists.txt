# only the headers are needed, python installations such as those of the
# manylinux images do not provide libpython
find_package(Python3 REQUIRED COMPONENTS Interpreter Development.Module)

if (WIN32)
    # Programs are linked without the default libraries, because the machine
    # they are compiled on may not have visual studio, and the one they run on
    # may not have its redistributable. The static C runtime, the import
    # library of kernel32 and the one of python are merged in the libraries of
    # rlc instead. A visual studio developer shell lists their directories in
    # the LIB environment variable. Define RLC_<NAME> to select another file,
    # relative to the build directory.
    foreach(name LIBCMT LIBVCRUNTIME LIBUCRT KERNEL32 LIBCPMT OLDNAMES)
        string(TOLOWER ${name} library)
        find_file(RLC_${name} NAMES ${library}.lib PATHS ENV LIB NO_DEFAULT_PATH)
        if (NOT RLC_${name})
            message(FATAL_ERROR "could not find ${library}.lib. Run cmake in a visual studio developer shell, or specify its location with RLC_${name}")
        endif()
        get_filename_component(path "${RLC_${name}}" ABSOLUTE BASE_DIR ${CMAKE_BINARY_DIR})
        message(STATUS "merging ${path} in the runtime")
        list(APPEND RLC_FUZZER_SYSTEM_LIBS ${path})
        # libFuzzer is written in C++ and uses names such as putenv, the other
        # programs need neither of these
        if (NOT name MATCHES "^(LIBCPMT|OLDNAMES)$")
            list(APPEND RLC_SYSTEM_LIBS ${path})
        endif()
    endforeach()

    # python3.lib is the stable abi, so that wrappers work with every python
    execute_process(
        COMMAND ${Python3_EXECUTABLE} -c "import sys; print(sys.base_prefix)"
        OUTPUT_VARIABLE RLC_PYTHON_PREFIX
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    file(TO_CMAKE_PATH "${RLC_PYTHON_PREFIX}" RLC_PYTHON_PREFIX)
    find_file(RLC_PYTHON3 NAMES python3.lib PATHS ${RLC_PYTHON_PREFIX}/libs NO_DEFAULT_PATH REQUIRED)

    find_program(RLC_LIB_TOOL NAMES lib llvm-lib REQUIRED)
endif()

rlcRuntime(runtime ${CMAKE_CURRENT_SOURCE_DIR}/src/Runtime.c MERGE ${RLC_SYSTEM_LIBS})
rlcRuntime(fuzzer ${CMAKE_CURRENT_SOURCE_DIR}/src/fuzz_target.c MERGE ${RLC_FUZZER_SYSTEM_LIBS})
rlcRuntime(pyrlc ${CMAKE_SOURCE_DIR}/python/native/call_python.c -I ${Python3_INCLUDE_DIRS} MERGE ${RLC_PYTHON3})

INSTALL(FILES src/Runtime.c DESTINATION include/rlc/runtime)
