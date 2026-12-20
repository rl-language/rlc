# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Rgb:
    Int r

cls<Rgb C> Paint:
    Bool unused

# CHECK: 11:13: error: the parameter C of Paint expects a value of type Rgb, not the type Int
fun main() -> Int:
    let x : Paint<Int>
    return 0
