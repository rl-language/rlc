# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# CHECK: error: Could not find matching function same_size(Int[9],Int[4])

fun<T, Int N> same_size(T[N] a, T[N] b) -> Int:
    return N

fun main() -> Int:
    let nine : Int[9]
    let four : Int[4]
    return same_size(nine, four)
