# RUN: rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib 2>/dev/null | FileCheck %s --check-prefix=FORMAT

# a value parameter can have an alternative type written in place
import string

enum Palette:
    none
    red

cls Rgb:
    Int r

# FORMAT: cls<Palette | Rgb C> Paint:
cls<Palette | Rgb C> Paint:
    Bool unused

fun<Palette | Rgb C> red_of(Paint<C> p) -> Int:
    let c = C
    if c is Rgb:
        return c.r
    return -1

fun main() -> Int:
    let a : Paint<Rgb{7}>
    let b : Paint<red>
    # CHECK: remark: Paint<red>
    static_print(type Paint<red>)
    if red_of(a) != 7:
        return 1
    if red_of(b) != -1:
        return 2
    return 0
