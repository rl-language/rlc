# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

enum Palette:
    none
    red

cls<Palette P> Tint:
    Bool unused

# CHECK: 12:13: error: the enum Palette has no member green, its members are: none red
fun main() -> Int:
    let x : Tint<green>
    return 0
