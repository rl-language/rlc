# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Rgb:
    Int r

cls Hsv:
    Int h

cls<Rgb C> Paint:
    Bool unused

# CHECK: 14:13: error: the value Hsv{1} is not a valid Rgb
fun main() -> Int:
    let x : Paint<Hsv{1}>
    return 0
