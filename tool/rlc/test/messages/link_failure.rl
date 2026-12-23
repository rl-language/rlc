# RUN: split-file %s %t
# RUN: not rlc %t/undefined.rl -o %t/undefined%exeext -i %stdlib --print-ir-on-failure=false 2>&1 | FileCheck %s
# RUN: not ls %t/undefined%exeext
# UNSUPPORTED: interpret, system-darwin

# A failed link must fail the compiler, or build systems go on.
# Not on macOS, where rlc links with -undefined dynamic_lookup, which leaves the
# symbols that nobody defines to be found when the program runs.

# CHECK: function_nobody_defines
# CHECK: error: linking failed

#--- undefined.rl
ext fun function_nobody_defines() -> Int

fun main() -> Int:
    return function_nobody_defines()
