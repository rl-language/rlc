# Two files with actions that import the same third file, whose actions are
# type checked while those that use them are.
# RUN: split-file %s %t
# RUN: rlc %t/main.rl -o %t/main%exeext -i %stdlib
# RUN: %t/main%exeext
# RUN: rlc %t/single.rl -o %t/single%exeext -i %stdlib
# RUN: %t/single%exeext

#--- common.rl
cls Board:
    Int x

act roll(ctx Board board) -> Roll:
    act face(Int value)
    board.x = board.x + value

#--- first.rl
import common

act first(ctx Board board) -> First:
    subaction*(board) r = roll(board)

#--- second.rl
import common

act second(ctx Board board) -> Second:
    subaction*(board) r = roll(board)
    subaction*(board) again = roll(board)

#--- main.rl
import first
import second

@classes
act play() -> Game:
    frm board : Board
    subaction*(board) f = first(board)
    subaction*(board) r = roll(board)
    subaction*(board) s = second(board)

fun main() -> Int:
    let game = play()
    game.face(1)
    game.face(2)
    game.face(3)
    game.face(4)
    if !game.is_done():
        return 1
    return game.board.x - 10

#--- single.rl
# the same in one file, from the action that uses the others to the used ones
act play() -> Game:
    frm total = 0
    subaction* s = outer()
    subaction* r = inner()
    total = s.sum + r.sum

act outer() -> Outer:
    frm sum : Int
    subaction* r = inner()
    sum = r.sum

act inner() -> Inner:
    frm sum : Int
    act face(Int value)
    sum = value

fun main() -> Int:
    let game = play()
    game.face(3)
    game.face(4)
    return game.total - 7
