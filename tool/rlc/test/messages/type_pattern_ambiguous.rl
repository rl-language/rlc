# RUN: rlc %s -o %t -i %stdlib --expect-fail --print-ir-on-failure=false 2>&1 | FileCheck %s

cls<A, B> Pair:
    A first
    B second

fun<T> view(type<Pair<Int, T>> P) -> type:
    return Int

fun<T> view(type<Pair<T, Bool>> P) -> type:
    return Bool

fun main() -> Int:
    # CHECK: ambiguous type overload for view
    static_print(type view(Pair<Int, Bool>))
    return 0
