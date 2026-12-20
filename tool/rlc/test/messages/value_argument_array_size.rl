# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls<Int[2] C> Pair:
    Bool unused

# CHECK: 8:13: error: expected 2 elements for Int[2], but 3 were given
fun main() -> Int:
    let x : Pair<[1, 2, 3]>
    return 0
