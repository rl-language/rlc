# RUN: rlc-lsp --annotated %s -i %stdlib | FileCheck %s

import collections.vector

cls Leaf:
    Int health
    #   ^ references
    # CHECK: diagnostics
    # CHECK-NEXT: references
    # CHECK-NEXT: [[@LINE+22]]:15 `health`
    # CHECK-NEXT: [[@LINE+31]]:33 `health`
    # CHECK-NEXT: [[@LINE+72]]:29 `health`
    # CHECK-NEXT: [[@LINE+88]]:15 `health`

cls Board:
    Leaf[3][2] slots
    Vector<Leaf> bag
    Leaf one

cls<T> Box:
    T item

using Alias = Board

act play() -> Game:
    frm board : Board
    act go(Int x)

map kinds:
    Int -> Int
    # each field belongs to the type before it
    Board.one.health -> Bool
    # ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `cls Board:`
    #     ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `Leaf one`
    #         ^ hover
    # CHECK-NEXT: hover
    # CHECK-NEXT: health: Int
    for<I, J> Alias.slots[I][J].health -> Byte
    #         ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `using Alias = Board`
    #               ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `Leaf[3][2] slots`
    #                           ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `Int health`
    # what is in a collection, and in a template
    Board.bag[Int], Box<Leaf>.item -> Bool
    #     ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `Vector<Leaf> bag`
    #                         ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `T item`
    # what an action has in its frame
    Game.board.one -> Bool
    #    ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `frm board : Board`
    #          ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `Leaf one`

using Row = Board.slots[Int]
#                 ^ definition
# CHECK-NEXT: definition
# CHECK-NEXT: `Leaf[3][2] slots`

fun same(Path<Board, "slots", Int> x) -> Board.slots[Int]:
    #                 ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `Leaf[3][2] slots`
    #                                          ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `Leaf[3][2] slots`
    return x

fun main() -> Int:
    let a : kinds(Board.one.health)
    #                       ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `Int health`
    let b : Box<Board.one>
    #                 ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `Leaf one`
    #   ^ hover
    # CHECK-NEXT: hover
    # CHECK-NEXT: b: Box<Board.one>
    let c : Row
    #       ^ hover
    # CHECK-NEXT: hover
    # CHECK-NEXT: using Row = Board.slots[Int]
    let board : Board
    # fields in expressions
    board.one.health = 1
    #     ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `Leaf one`
    return 0
