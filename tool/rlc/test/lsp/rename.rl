# RUN: rlc-lsp --annotated %s -i %stdlib | FileCheck %s

# CHECK: diagnostics
# CHECK-NEXT: rename newName=Table
# CHECK-NEXT: [[@LINE+20]]:5 `Board` -> `Table`
# CHECK-NEXT: [[@LINE+32]]:5 `Board` -> `Table`
# CHECK-NEXT: [[@LINE+32]]:12 `Board` -> `Table`
# CHECK-NEXT: [[@LINE+32]]:23 `Board` -> `Table`
# CHECK-NEXT: [[@LINE+34]]:13 `Board` -> `Table`
# CHECK-NEXT: [[@LINE+41]]:13 `Board` -> `Table`
# CHECK-NEXT: [[@LINE+41]]:23 `Board` -> `Table`
# CHECK-NEXT: [[@LINE+41]]:12 `Board` -> `Table`
# CHECK-NEXT: [[@LINE+43]]:24 `Board` -> `Table`
# CHECK-NEXT: rename newName=Rank
# CHECK-NEXT: [[@LINE+18]]:6 `Side` -> `Rank`
# CHECK-NEXT: [[@LINE+23]]:27 `Side` -> `Rank`
# CHECK-NEXT: [[@LINE+31]]:5 `Side` -> `Rank`

cls Leaf:
    Int health

# an enum and a class
cls Unused:
    Bool x
cls Board:
#   ^ rename newName=Table
    Leaf[3][2] slots
    Leaf one

cls<T> Box:
    T item

enum Side:
#    ^ rename newName=Rank
    left

map kinds:
    Board, Leaf -> Int
    for<I> Board.slots[I][Side] -> Box<I>
    Box<Leaf>.item -> Board.one

# the class before a parameter, and the one of a map
cls<Exactly<Board> K> Named:
    K kind

trait<T> Shape:
    fun area(T shape) -> Int
cls<Side S> Tint:
    Int x

using Row = Board.slots[Int]
map shapes -> Exactly<Board>:
    Int -> Board

fun main() -> Int:
    let x : kinds(Path<Board, "one">)
    return 0
