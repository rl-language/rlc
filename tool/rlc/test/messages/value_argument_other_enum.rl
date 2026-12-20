# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

enum Palette:
    none
    red

enum Shade:
    dark

cls<Palette P> Tint:
    Bool unused

# CHECK: 15:13: error: the value Shade::dark is not a member of the enum Palette
fun main() -> Int:
    let x : Tint<Shade::dark>
    return 0
