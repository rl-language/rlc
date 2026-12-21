# RUN: rlc %s -o %t -i %stdlib --type-checked 2>&1 | FileCheck %s

# an Int constant can be the argument of an Int template parameter wherever a
# type is written, without errors, and keeps its value in the type. It is
# still accepted by a type parameter, as an integer literal is.

import bounded_arg

const ROWS = 11

cls<Int K> Sized:
    Int[K] data

cls<T> Box:
    Bool unused

# CHECK-NOT: error
using Row = BInt<0, ROWS>
using Boxed = Box<ROWS>

cls Holder:
    Sized<ROWS> field

fun take(BInt<0, ROWS> value) -> Int:
    return value.value

fun main() -> Int:
    # CHECK: remark: BInt<0, 11>
    static_print(type Row)
    let r : Row
    let local : Sized<ROWS>
    let h : Holder
    return take(r)
