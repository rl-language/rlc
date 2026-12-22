import serialization.print

act play() -> Game:
    frm board : Int[3][3]
    frm shots = 0
    frm hits = 0
    while shots < 5 and hits < 2:
        act fire(Int x, Int y) {
            x >= 0 and x < 3 and y >= 0 and y < 3 and board[y][x] == 0
        }
        shots = shots + 1
        if y == 1 and (x == 0 or x == 1):
            board[y][x] = 2
            hits = hits + 1
        else:
            board[y][x] = 1

fun main() -> Int:
    let game = play()
    game.fire(2, 0)
    print(can game.fire(2, 0))
    game.fire(0, 1)
    game.fire(1, 1)
    print(game.hits)
    print(game.is_done())
    return 0
