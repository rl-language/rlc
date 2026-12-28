# RUN: rlc %s -i %stdlib --format > %t.rl
# RUN: FileCheck %s --input-file %t.rl
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -
# RUN: rlc %t.rl -i %stdlib -o %t
# RUN: %t%exeext

# Paths are written in their short form wherever a type can be, unless the
# short form would not be read back as the same type.

using Idx = Int

enum Side:
    left
    right

cls Leaf:
    Int health

cls<Int N> Num:
    Int unused

cls<T> Box:
    T item
    Leaf[2] items

cls Board:
    Leaf[3][2] slots
    Leaf one

trait<T> Numbered:
    fun number(T x) -> Int

fun identity(type T) -> type:
    return T

act play() -> Game:
    frm board : Board
    act go(Int x)

map kinds:
    Int -> Int
    # CHECK: {{^}}  Board.one.health -> Bool{{$}}
    Path<Board, "one", "health"> -> Bool
    # CHECK: {{^}}  Board.slots[Idx] -> Bool{{$}}
    Board.slots[Idx] -> Bool
    # CHECK: {{^}}  Board.slots[Side][Bool].health -> Byte{{$}}
    Board.slots[Side][Bool].health -> Byte
    # only a name can be between the brackets
    # CHECK: {{^}}  Path<Board, "slots", Num<2>> -> Byte{{$}}
    Path<Board, "slots", Num<2>> -> Byte
    # CHECK: {{^}}  for<T> Box<T>.items[T] -> Bool{{$}}
    for<T> Box<T>.items[T] -> Bool
    # CHECK: {{^}}  for<Numbered T> Board.slots[T][Int] -> Bool{{$}}
    for<Numbered T> Board.slots[T][Int] -> Bool
    # CHECK: {{^}}  for<I> Game.board.slots[I][Int].health -> Bool{{$}}
    for<I> Game.board.slots[I][Int].health -> Bool

# CHECK: {{^}}using Row = Game.board.slots[Int]{{$}}
using Row = Game.board.slots[Int]

# CHECK: {{^}}cls Holder:{{$}}
cls Holder:
    # CHECK: {{^}}  Board.one field{{$}}
    Board.one field

# CHECK: {{^}}fun same(Board.slots[Bool] x, Path<Board> root) -> Board.slots[Bool]:{{$}}
fun same(Board.slots[Bool] x, Path<Board> root) -> Board.slots[Bool]:
    return x

fun main() -> Int:
    # CHECK: {{^}}  let row : Board.slots[Int]{{$}}
    let row : Board.slots[Int]
    # CHECK: {{^}}  let boxed : Box<Board.one>{{$}}
    let boxed : Box<Path<Board, "one">>
    # CHECK: {{^}}  let called : identity(Board.one){{$}}
    let called : identity(Board.one)
    # CHECK: {{^}}  let root : identity(Board).one{{$}}
    let root : identity(Board).one
    # an array of paths, not a path with one more index
    # CHECK: {{^}}  let many : Path<Board, "one">[3][2]{{$}}
    let many : Path<Board, "one">[3][2]
    # CHECK: {{^}}  let kind : kinds(Board.one.health){{$}}
    let kind : kinds(Board.one.health)
    # CHECK: {{^}}  if !(called is Board.one):{{$}}
    if !(called is Board.one):
        return 1
    if !(kind is Bool):
        return 2
    return 0
