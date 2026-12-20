# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Rgb:
    Int r
    Int g

cls<Rgb C> Paint:
    Bool unused

# CHECK: 12:13: error: the fields of a Rgb are given either all by name or all in order
fun main() -> Int:
    let x : Paint<Rgb{1, g: 2}>
    return 0
