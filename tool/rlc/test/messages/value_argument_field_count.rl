# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Rgb:
    Int r
    Int g

cls<Rgb C> Paint:
    Bool unused

# CHECK: 12:13: error: Rgb has 2 fields, but 3 values were given
fun main() -> Int:
    let x : Paint<Rgb{1, 2, 3}>
    return 0
