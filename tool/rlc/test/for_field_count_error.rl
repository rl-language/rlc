# RUN: not rlc %s -i %stdlib -o %t 2>&1 | FileCheck %s
# RUN: not rlc %s -i %stdlib --interpret=main -o %t 2>&1 | FileCheck %s
# UNSUPPORTED: interpret
# CHECK: parallel field iteration requires classes with equal field counts

cls Two:
    Int a
    Int b

cls One:
    Bool a

fun<A, B> compare(A lhs, B rhs) -> Int:
    let n = 0
    for a, b of lhs, rhs:
        n = n + 1
    return n

fun main() -> Int:
    let lhs : Two
    let rhs : One
    return compare(lhs, rhs)
