# RUN: split-file %s %t
# RUN: chmod +x %t/bin/clang
# RUN: not rlc %t/game.rl -o %t/fuzzer -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --clang %t/bin/clang --print-ir-on-failure=false 2>&1 | FileCheck %s
# RUN: not ls %t/fuzzer
# RUN: not rlc %t/game.rl -o %t/fuzzer -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --clang %t/bin/missing --print-ir-on-failure=false 2>&1 | FileCheck %s --check-prefix=MISSING
# RUN: not ls %t/fuzzer
# UNSUPPORTED: interpret, system-windows, system-darwin

# The runtime libraries are searched where the clang given says it keeps
# them, and the error tells which one is missing.

# CHECK: error: could not find libclang_rt.{{.*}} in /nowhere/clang/18.
# CHECK-SAME: --clang
# MISSING: error: cannot execute Clang
# MISSING-SAME: bin/missing
# MISSING-SAME: --clang

#--- bin/clang
#!/bin/sh
[ "$1" = "--print-resource-dir" ] && echo /nowhere/clang/18

#--- game.rl
import action

@classes
act play() -> Game:
    act pick(Bool choice)
