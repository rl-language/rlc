import machine_learning
import bounded_arg

using Coord = BInt<0, 3>

@classes
act play() -> Game:
    frm board : BInt<0, 3>[3][3]
    frm shots : BInt<0, 6>
    frm hits : BInt<0, 3>
    frm left : Hidden<Int>
    frm row : Hidden<Int>

    act place(BInt<0, 2> x, Coord y)
    left.value = x.value
    row.value = y.value

    while shots.value < 5 and hits.value < 2:
        act fire(Coord column, Coord line) {
            board[line.value][column.value].value == 0
        }
        let cx = column.value
        let cy = line.value
        shots.value = shots.value + 1
        if cy == row.value and (cx == left.value or cx == left.value + 1):
            board[cy][cx].value = 2
            hits.value = hits.value + 1
        else:
            board[cy][cx].value = 1

fun fuzz(Vector<Byte> input):
    let game = play()
    let move : AnyGameAction
    parse_and_execute(game, move, input)
    assert(game.hits.value <= game.shots.value, "More hits than shots")

fun get_num_players() -> Int:
    return 1

fun get_current_player(Game game) -> Int:
    if game.is_done():
        return -4
    let x : BInt<0, 2>
    let y : Coord
    if can game.place(x, y):
        return -1
    return 0

fun score(Game game, Int player_id) -> Float:
    if !game.is_done():
        return 0.0
    if game.hits.value == 2:
        return 1.0
    return -1.0
