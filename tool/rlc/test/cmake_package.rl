# The functions of the CMake package, in a project that finds it in a
# directory laid out as the one pip installs. The rlc in PATH is one that
# fails, to check that the installed one is used.
#
# RUN: rm -rf %t && split-file %s %t && chmod +x %t/path/rlc
# RUN: %cmake_package %t/prefix
# RUN: env PATH=%t/path:%PATH% cmake -G Ninja -S %t -B %t/build -Drlc_DIR=%t/prefix/share/rlc/cmake
# RUN: env PATH=%t/path:%PATH% ninja -C %t/build
# RUN: env PATH=%t/path:%PATH% ninja -C %t/build both fast | FileCheck %s --check-prefix=BUILD
# RUN: ninja -C %t/build all both fast | FileCheck %s --check-prefix=AGAIN
# RUN: %t/build/fast.bin
# RUN: python %t/load.py %t/build
#
# A test shows the message of what failed, preconditions included, and only
# good.rl passes.
# RUN: not ctest --test-dir %t/build --output-on-failure -j 3 | FileCheck %s --check-prefix=TEST
#
# The fuzzer finds the failed precondition, and stops the build.
# RUN: not ninja -C %t/build fuzz 2>&1 | FileCheck %s --check-prefix=FUZZ
#
# These need no function fuzz, and one plays another action than play.
# RUN: not ninja -C %t/build legal 2>&1 | FileCheck %s --check-prefix=LEGAL
# RUN: not ninja -C %t/build bytes 2>&1 | FileCheck %s --check-prefix=BYTES
# RUN: ninja -C %t/build count_files
# RUN: grep -q "class AnyCounterAction" %t/build/count.py
#
# Mistakes are errors when the project is configured.
# RUN: not cmake -G Ninja -S %t -B %t/bad1 -Drlc_DIR=%t/prefix/share/rlc/cmake -DMISTAKE=misspelled 2>&1 | FileCheck %s --check-prefix=MISSPELLED
# RUN: not cmake -G Ninja -S %t -B %t/bad2 -Drlc_DIR=%t/prefix/share/rlc/cmake -DMISTAKE=same_name 2>&1 | FileCheck %s --check-prefix=SAME-NAME
# RUN: not cmake -G Ninja -S %t -B %t/bad3 -Drlc_DIR=%t/prefix/share/rlc/cmake -DMISTAKE=no_input 2>&1 | FileCheck %s --check-prefix=NO-INPUT
# RUN: not cmake -G Ninja -S %t -B %t/bad4 -Drlc_DIR=%t/prefix/share/rlc/cmake -DMISTAKE=too_new 2>&1 | FileCheck %s --check-prefix=TOO-NEW
# RUN: not cmake -G Ninja -S %t -B %t/bad5 -Drlc_DIR=%t/prefix/share/rlc/cmake -DMISTAKE=fuzz_mode 2>&1 | FileCheck %s --check-prefix=FUZZ-MODE
# REQUIRES: has_cmake
# UNSUPPORTED: interpret

# BUILD-DAG: lib{{.*}}first_python
# BUILD-DAG: lib{{.*}}second_python
# AGAIN: no work to do

# TEST-DAG: good {{.*}}Passed
# TEST-DAG: broken.rl:2:5 error: two is not three
# TEST-DAG: function positive called without respecting precondition
# TEST: 33% tests passed, 2 tests failed out of 3

# FUZZ: -runs=100000 -seed=1 -max_len=4 -len_control=0
# FUZZ: function small called without respecting precondition

# LEGAL: pick {count:
# LEGAL: the counter went over ten
# BYTES-NOT: pick {
# BYTES: the counter went over ten

# FUZZ-MODE: rlc: FUZZ_MODE and FUZZ_PRINT need FUZZ
# MISSPELLED: rlc: unknown arguments: OPTIMISE
# SAME-NAME: the target x cannot have the name of its output
# NO-INPUT: rlc_add_test: INPUT is missing
# TOO-NEW: with requested version "99.0"

#--- CMakeLists.txt
cmake_minimum_required(VERSION 3.21)
project(Game LANGUAGES NONE)
find_package(rlc 0.5 REQUIRED)
enable_testing()

rlc(fast OPTIMIZE INPUT precondition.rl OUTPUT fast.bin INCLUDES src)
rlc(first INPUT src/values.rl PYTHON first.py)
rlc(second OPTIMIZE INPUT "${CMAKE_CURRENT_SOURCE_DIR}/precondition.rl" PYTHON sub/second.py INCLUDES src)
add_custom_target(both DEPENDS first second)
add_dependencies(both first second)

# in another directory than the one that found the package
add_subdirectory(tests)
rlc_add_fuzzer(fuzz INPUT fuzz.rl INCLUDES src RUNS 100000 SEED 1 MAX_LEN 4)
rlc_add_fuzzer(legal INPUT count.rl ACTION count MODE legal PRINT actions RUNS 100000 SEED 1)
rlc_add_fuzzer(bytes INPUT count.rl ACTION count MODE bytes PRINT nothing RUNS 1000000 SEED 1)
rlc(count_files INPUT count.rl PYTHON count.py ACTION count ENTRIES learn)

if (MISTAKE STREQUAL misspelled)
    rlc(x OPTIMISE INPUT fuzz.rl OUTPUT x.bin)
elseif (MISTAKE STREQUAL same_name)
    rlc(x INPUT fuzz.rl OUTPUT x)
elseif (MISTAKE STREQUAL no_input)
    rlc_add_test(x INCLUDES src)
elseif (MISTAKE STREQUAL too_new)
    find_package(rlc 99.0 REQUIRED)
elseif (MISTAKE STREQUAL fuzz_mode)
    rlc(x INPUT fuzz.rl OUTPUT x.bin FUZZ_MODE legal)
endif()

#--- tests/CMakeLists.txt
rlc_add_test(good INPUT good.rl INCLUDES ../src)
rlc_add_test(broken INPUT broken.rl)
rlc_add_test(precondition INPUT ../precondition.rl INCLUDES ../src)

#--- path/rlc
#!/bin/sh
echo "the rlc in PATH was used"
exit 1

#--- src/values.rl
fun positive(Int x) -> Int { x > 0 }:
    return x

fun two() -> Int:
    return 2

#--- tests/good.rl
import values

fun main() -> Int:
    assert(positive(two()) == 2, "two is positive")
    return 0

#--- tests/broken.rl
fun main() -> Int:
    assert(2 == 3, "two is not three")
    return 0

#--- precondition.rl
import values

fun main() -> Int:
    let i = positive(-5)
    return 0

#--- fuzz.rl
import action

fun small(Int x) { x != 4 }:
    return

fun fuzz(Vector<Byte> input):
    small(input.size())

#--- count.rl
import action

@classes
act count() -> Counter:
    frm total = 0
    while total < 100:
        act pick(BInt<1, 6> count)
        total = total + count.value
        assert(total <= 10, "the counter went over ten")

#--- load.py
import importlib.util
import sys
from pathlib import Path

build = Path(sys.argv[1])
for path in [build / "first.py", build / "sub" / "second.py"]:
    spec = importlib.util.spec_from_file_location(path.stem, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    assert module.two() == 2
