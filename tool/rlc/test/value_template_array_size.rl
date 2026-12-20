# RUN: rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s
# RUN: %t%exeext

import string

enum Palette:
    none
    red

cls Face:
    StringLiteral text
    Palette color

cls<Int N, Face[N] Faces> Cell:
    Bool unused

using Two = Cell<[Face{}, Face{"X", red}]>
using Three = Cell<3, [Face{}, Face{"X", red}, Face{"O"}]>

fun<Int N, Face[N] Faces> count(Cell<N, Faces> c) -> Int:
    return N

fun<Int N, Face[N] Faces> last(Cell<N, Faces> c) -> StringLiteral:
    return Faces[N - 1].text

fun main() -> Int:
    # CHECK: Cell<2, [Face{}, Face{text: "X", color: red}]>
    static_print(type Two)
    # CHECK: Cell<3, [Face{}, Face{text: "X", color: red}, Face{text: "O"}]>
    static_print(type Three)
    let a : Two
    let b : Three
    if count(a) != 2:
        return 1
    if count(b) != 3:
        return 2
    if !(s(last(b)) == "O"):
        return 3
    return 0
