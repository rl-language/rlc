# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

enum Palette:
    none
    red

enum Shade:
    red
    dark

using Two = Palette | Shade

cls<Two C> Both:
    Bool unused

# CHECK: 18:13: error: the value red matches more than one type of Two
fun main() -> Int:
    let x : Both<red>
    return 0
