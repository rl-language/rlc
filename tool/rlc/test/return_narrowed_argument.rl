# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s

# Returning or copying what `is` narrowed copies it, as with any other argument.

import string
import serialization.print

fun<V> text_of(V value) -> String:
    if value is String:
        return value
    return "a number"s

fun<V> append_twice(V value) -> String:
    if value is String:
        let copied = value
        copied.append(value)
        return copied
    return "a number"s

fun string_in(Int | String any) -> String:
    if any is String:
        return any
    return "a number"s

fun main() -> Int:
    let text = "hello"s
    let returned = text_of(text)
    returned.append(" there")
    let twice = append_twice(text)
    let any : Int | String
    any = text
    let inside = string_in(any)
    inside.append("!")
    # CHECK: hello
    print(text)
    # CHECK-NEXT: hello there
    print(returned)
    # CHECK-NEXT: hellohello
    print(twice)
    # CHECK-NEXT: hello!
    print(inside)
    # CHECK-NEXT: hello
    print(string_in(any))
    # CHECK-NEXT: a number
    print(text_of(3))
    return 0
