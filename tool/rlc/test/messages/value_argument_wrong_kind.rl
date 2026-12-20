# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls<Int N> Grid:
    Bool unused

# CHECK: 8:13: error: the value 2.5 is not a valid Int
fun main() -> Int:
    let x : Grid<2.5>
    return 0
