# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls<T> Box:
    Bool unused

# CHECK: 8:13: error: the parameter T of Box expects a type, not the value 3.5
fun main() -> Int:
    let x : Box<3.5>
    return 0
