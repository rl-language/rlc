# RUN: rlc %s -o %t%exeext -i %stdlib
# RUN: %t%exeext | FileCheck %s
# RUN: rlc %s -i %stdlib --interpret 2>/dev/null | FileCheck %s

# The type of the field of a loop is known only when the loop is expanded.

import string
import serialization.print

cls First:
    Int x

cls Second:
    Int y

cls Whole:
    First first
    Second second

fun<T> print_held(T value):
    for field of value:
        using Type = type(field)
        if value is Type:
            print(type_name(Type))

fun main() -> Int:
    let whole : Whole
    # CHECK: first First
    # CHECK-NEXT: Int in First
    # CHECK-NEXT: second Second
    # CHECK-NEXT: Int in Second
    for name, field of whole:
        using Type = type(field)
        print(s(name) + " "s + s(type_name(Type)))
        for inner of field:
            using Inner = type(inner)
            print(s(type_name(Inner)) + " in "s + s(type_name(Type)))
    let held : First | Second
    # CHECK-NEXT: First
    print_held(held)
    let second : Second
    held = second
    # CHECK-NEXT: Second
    print_held(held)
    return 0
