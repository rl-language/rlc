# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Rgb:
    Int r
    Int g

cls<Rgb C> Paint:
    Bool unused

# CHECK: 12:13: error: Rgb has no field named b, its fields are: r g
fun main() -> Int:
    let x : Paint<Rgb{r: 1, b: 2}>
    return 0
