# RUN: rlc %s -o %t -i %stdlib && %t%exeext

# A small board game with artwork, for the interface in harbor_ui.rl. Two
# smugglers sail between ten places at irregular positions of a map. Each
# has a secret place to reach. A roll of the die tells how far a ship can
# go, and a player can post one of two guards on a place instead, which
# nobody can enter.
import action
import bounded_arg
import machine_learning

fun place_columns() -> Int[10]:
    return [60, 150, 90, 250, 330, 210, 400, 470, 310, 440]

fun place_rows() -> Int[10]:
    return [70, 40, 190, 110, 50, 230, 160, 60, 280, 270]

const PLACE_X = place_columns()
const PLACE_Y = place_rows()

using Place = BInt<0, 10>
using GuardId = BInt<0, 2>

enum Phase:
    rolling
    sailing

    fun equal(Phase other) -> Bool:
        return self.value == other.value

cls Ship:
    BInt<0, 2> captain
    Place place
    HiddenInformation<Place> goal

cls Guard:
    Bool posted
    Place place

cls Harbor:
    Ship[2] ships
    Guard[2] guards
    # the order of the wind, which nobody knows
    Hidden<Int> wind
    Int current
    Int die
    Int winner
    Phase phase

    fun is_free(Int place) -> Bool:
        let i = 0
        while i < 2:
            if self.guards[i].posted and self.guards[i].place.value == place:
                return false
            if self.ships[i].place.value == place:
                return false
            i = i + 1
        return true

    fun in_reach(Int place) -> Bool:
        let from = self.ships[self.current].place.value
        let dx = PLACE_X[from] - PLACE_X[place]
        let dy = PLACE_Y[from] - PLACE_Y[place]
        let reach = 100 + self.die * 25
        return dx * dx + dy * dy <= reach * reach

@classes
act play() -> Game:
    frm board : Harbor
    board.winner = -1
    board.ships[1].captain = 1
    board.ships[0].place = 0
    board.ships[1].place = 9
    board.ships[0].goal.value = 7
    board.ships[0].goal.owner = 0
    board.ships[1].goal.value = 2
    board.ships[1].goal.owner = 1
    board.wind.value = 41
    while board.winner == -1:
        board.phase = Phase::rolling
        act roll(BInt<1, 7> face)
        board.die = face.value
        board.phase = Phase::sailing
        actions:
            act sail(Place place) { board.is_free(place.value), board.in_reach(place.value) }
                board.ships[board.current].place = place
                if place.value == board.ships[board.current].goal.value.value:
                    board.winner = board.current
            act post(GuardId guard, Place place) {
                board.is_free(place.value),
                board.in_reach(place.value),
                !board.guards[guard.value].posted
            }
                board.guards[guard.value].posted = true
                board.guards[guard.value].place = place
            act wait()
        board.current = 1 - board.current

fun get_current_player(Game game) -> Int:
    if game.is_done():
        return -4
    if game.board.phase == Phase::rolling:
        return -1
    return game.board.current

fun get_num_players() -> Int:
    return 2

fun score(Game game, Int player_id) -> Float:
    if game.board.winner == -1:
        return 0.0
    if game.board.winner == player_id:
        return 1.0
    return -1.0

fun die(Int value) -> BInt<1, 7>:
    let face : BInt<1, 7>
    face = value
    return face

fun at(Int value) -> Place:
    let place : Place
    place = value
    return place

fun main() -> Int:
    let game = play()
    let guard : GuardId
    game.roll(die(1))
    if can game.sail(at(9)):
        return 1
    game.sail(at(1))
    game.roll(die(6))
    game.post(guard, at(7))
    game.roll(die(6))
    if can game.sail(at(7)):
        return 2
    return 0
