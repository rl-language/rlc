# only the headers are needed, python installations such as those of the
# manylinux images do not provide libpython
find_package(Python3 REQUIRED COMPONENTS Interpreter Development.Module)

if (WIN32)
    # Programs are linked without the default libraries, because the machine
    # they are compiled on may not have visual studio. The import libraries of
    # the C runtime, of kernel32 and of python are merged in the ones of rlc
    # instead. A visual studio developer shell lists their directories in the
    # LIB environment variable. Look for the exact file names there, because
    # find_library would accept libucrt.lib, the static C runtime, for ucrt.
    # Define RLC_<NAME> to select another file, relative to the build directory.
    foreach(name MSVCRT VCRUNTIME UCRT KERNEL32)
        string(TOLOWER ${name} library)
        find_file(RLC_${name} NAMES ${library}.lib PATHS ENV LIB NO_DEFAULT_PATH)
        if (NOT RLC_${name})
            message(FATAL_ERROR "could not find ${library}.lib. Run cmake in a visual studio developer shell, or specify its location with RLC_${name}")
        endif()
        get_filename_component(path "${RLC_${name}}" ABSOLUTE BASE_DIR ${CMAKE_BINARY_DIR})
        message(STATUS "merging ${path} in the runtime")
        list(APPEND RLC_SYSTEM_LIBS ${path})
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
rlcRuntime(fuzzer ${CMAKE_CURRENT_SOURCE_DIR}/src/fuzz_target.c MERGE ${RLC_SYSTEM_LIBS})
rlcRuntime(pyrlc ${CMAKE_SOURCE_DIR}/python/native/call_python.c -I ${Python3_INCLUDE_DIRS} MERGE ${RLC_PYTHON3})

INSTALL(FILES src/Runtime.c DESTINATION include/rlc/runtime)
