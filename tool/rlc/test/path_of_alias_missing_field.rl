# RUN: not rlc %s -i %stdlib --type-checked 2>&1 | FileCheck %s

# Paths may start from another name of a class, or from a call that returns it.

cls Leaf:
    Int health

cls Board:
    Leaf one

using Other = Board

fun identity(type T) -> type:
    return T

map kinds:
    Int -> Int
    Board.one -> Bool

fun main() -> Int:
    let right : kinds(Other.one)
    let also_right : identity(Board).one
    # CHECK-NOT: no field 'one'
    # CHECK: error: no field 'missing' on Board
    let wrong : kinds(Other.missing)
    return 0
