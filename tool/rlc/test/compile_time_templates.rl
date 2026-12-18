# RUN: rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib 2>/dev/null > %t.rl
# RUN: rlc %t.rl --format -i %stdlib 2>/dev/null | diff %t.rl -

import collections.vector

fun storage(type T) -> type:
    if T is Int:
        return Float
    return Vector<T>

fun is_number(type T) -> Bool:
    return T is Int or T is Float

fun size_of(type T) -> Int:
    if is_number(T):
        return 8
    return 1

fun<U> measure(U value) -> Int:
    if value is Float:
        return 1
    return 2

# calls that depend on T are evaluated for each instantiation
fun<T> describe(T value) -> Int:
    # CHECK: compile_time_templates.rl:[[# @LINE + 3]]:5: remark: Float
    # CHECK: compile_time_templates.rl:[[# @LINE + 2]]:5: remark: Vector<Bool>
    # CHECK-NOT: remark: Float
    static_print(type storage(T))
    let kept : storage(T)
    let copy = kept
    return size_of(T) * 10 + measure(copy)

fun main() -> Int:
    if describe(3) != 81:
        return 1
    if describe(true) != 12:
        return 2
    # the same instantiation is evaluated once
    if describe(4) != 81:
        return 3
    return 0
