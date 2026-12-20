# RUN: rlc %s -o %t -i %stdlib --sanitize && %t%exeext | FileCheck %s
# RUN: rlc --interpret %s -i %stdlib | FileCheck %s

# Every variable of a loop over the fields of several values has the type of
# the field, so template functions can be called on any of them.

import string
import serialization.print

cls Pair:
    Int count
    String label

fun<T> show(T value, String out):
    insert_formatted(value, out)

fun join_fields(Pair a, Pair b) -> String:
    let out : String
    for left, right of a, b:
        show(left, out)
        out.append("/")
        show(right, out)
        out.append(" ")
    return out

fun main() -> Int:
    let a : Pair
    a.count = 1
    a.label = "one"s
    let b : Pair
    b.count = 2
    b.label = "two"s
    # CHECK: 1/2 one/two
    print(join_fields(a, b))
    return 0
