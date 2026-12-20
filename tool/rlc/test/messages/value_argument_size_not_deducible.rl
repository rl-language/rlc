# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls<Int N, Int[N] Values> Row:
    Bool unused

# CHECK: 8:13: error: cannot deduce the parameter N of Row, write the array as [...] or give it explicitly
fun main() -> Int:
    let x : Row<3>
    return 0
