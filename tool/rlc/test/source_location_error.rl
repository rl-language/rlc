# RUN: split-file %s %t
# RUN: not rlc %t/diagnose.rl -i %stdlib --interpret=diagnose -o %t/out 2>&1 | FileCheck %s
# RUN: not rlc %t/no_call.rl -i %stdlib --type-checked -o %t/out 2>&1 | FileCheck %s --check-prefix=NO-CALL
# UNSUPPORTED: interpret

#--- diagnose.rl
import diagnostics

map choose:
    Int -> Bool
    for<T> T -> Bool

fun diagnose() -> Int:
    let location = source_location(choose(Float))
    error_at(location, "bad fallback")
    return 0

# CHECK: diagnose.rl:5:17: error: bad fallback
# CHECK-NEXT: for<T> T -> Bool

#--- no_call.rl
fun main() -> Int:
    let location = source_location(Int)
    return 0

# NO-CALL: error: source_location requires a type returned by a compile time call
