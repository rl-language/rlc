# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

enum Palette:
    none
    red

cls Rgb:
    Int r

using Color = Palette | Rgb

cls<Color C> Either:
    Bool unused

# CHECK: 17:13: error: the value green matches no type of Color
fun main() -> Int:
    let x : Either<green>
    return 0
