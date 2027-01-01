# A fixed game position for the before and after pictures in the UI reference.
import ui.scene
import action
import bounded_arg
import hidden
import string
import collections.vector

enum Shade:
    blue
    orange

cls Unit:
    Int id
    Int health
    Int x
    Int y
    Int owner
    Int color

cls Player:
    Int score
    Int coins
    Int[3] cards

cls Card:
    Int kind
    Int price

cls Door:
    Int number

cls Pixel:
    Int x
    Int y

fun pixel(Int x, Int y) -> Pixel:
    let p : Pixel
    p.x = x
    p.y = y
    return p

cls Shot:
    Pixel start
    Pixel end

@classes
act play() -> Game:
    frm turn = 7
    frm score = 42
    frm coins = 5
    frm story = "At dawn the wind shifts. The ships leave the harbor."s
    frm color = Shade::orange
    frm board : BInt<0, 3>[3][3]
    board[0][0] = 1
    board[1][1] = 2
    board[2][1] = 1
    frm hand : Int[6]
    frm units : Unit[3]
    frm players : Player[2]
    frm card = 1
    frm offer : Card
    frm secret : HiddenInformation<Card>
    frm target : Unit | Door
    frm picked = 0
    offer.kind = 1
    offer.price = 3
    secret.owner = 0
    secret.value = offer
    players[0].score = 42
    players[0].coins = 5
    for i in range(6):
        hand[i] = i + 1
        players[i / 3].cards[i % 3] = i + 1
    for i in range(3):
        units[i].id = 7 + i
        units[i].health = 4 + 2 * i
        units[i].x = i
        units[i].y = (i + 1) % 3
        units[i].owner = i % 2
        units[i].color = i % 2
    while true:
        actions:
            act wait()
                turn = turn + 1
            act end_move()
            act paint(Shade color) {color.as_int() != 0}
            act pick(Int id)
                picked = id
            act heal(Int unit, Int amount) {unit >= 0, unit < 3}
                units[unit].health = units[unit].health + amount
            act shoot(Int unit, Int target) {unit >= 0, unit < 3, target >= 0, target < 3, unit != target}
                units[target].health = units[target].health - 1
            act mark(BInt<0, 3> x, BInt<0, 3> y) {board[y.value][x.value].value == 0}
                board[y.value][x.value] = 1
            act stack()
                units[0].x = units[1].x
                units[0].y = units[1].y
            act move()
                units[0].x = 2

fun get_current_player(Game game) -> Int:
    return 0

fun get_num_players() -> Int:
    return 2

fun unit_count(Game game) -> Int:
    return 3

fun is_last(Game game) -> Bool:
    return game.turn == 10

fun turns_left(Game game) -> Int:
    return 10 - game.turn

fun health_of(Game game, Int unit) -> Int:
    return game.units[unit].health

fun size_of(Unit unit) -> Int:
    return 10 + unit.health

fun owner_color(Unit unit) -> Rgb:
    if unit.owner == 0:
        return rgb(52, 112, 205)
    return rgb(190, 62, 70)

fun shore(Game game) -> Vector<Pixel>:
    let corners : Vector<Pixel>
    corners.append(pixel(30, 4))
    corners.append(pixel(56, 50))
    corners.append(pixel(4, 50))
    return corners

fun unit_x(Game game, Int unit) -> Int:
    return 20 + game.units[unit].x * 40

fun unit_y(Game game, Int unit) -> Int:
    return 20 + game.units[unit].y * 40

fun unit_at(Game game, Int unit) -> Pixel:
    return pixel(unit_x(game, unit), unit_y(game, unit))

fun card_at(Game game, Int player, Int card) -> Pixel:
    return pixel(20 + card * 40, 20 + player * 60)

fun square_x(Game game, Int x, Int y) -> Int:
    return 20 + x * 40

fun square_y(Game game, Int x, Int y) -> Int:
    return 20 + y * 40

fun square_at(Game game, Int x, Int y) -> Pixel:
    return pixel(square_x(game, x, y), square_y(game, x, y))

fun shot(Game game, GameShoot action) -> Shot:
    let result : Shot
    result.start = unit_at(game, action.unit)
    result.end = unit_at(game, action.target)
    return result

fun falls(Shot shot, Int progress) -> Pixel:
    return pixel(shot.start.x, shot.start.y + progress * progress / 10000)

fun missing_health(Game game, Int unit) -> Int:
    return 10 - game.units[unit].health

fun heal_fully(Game game, Int unit) -> GameHeal:
    let action : GameHeal
    action.unit = unit
    action.amount = 10 - game.units[unit].health
    return action
