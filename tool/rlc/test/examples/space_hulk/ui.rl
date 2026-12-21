# RUN: rlc %s --type-checked -i %stdlib -i %S
# RUN: env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %s -i %S --stdlib %stdlib --rlc rlc --frames 40 --move-every 1 --fps 1000 --seed 4 --actions
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# The interface of space hulk, where every action can be given with the
# mouse: the map with the units over it, the state of the game, and the
# orders for the selected unit. Run it with
#
#     rlc-pygame tool/rlc/test/examples/space_hulk/ui.rl -i tool/rlc/test/examples/space_hulk
#
# A click on a unit selects it, and the orders and the turns act on the
# selected unit. A right click on a unit makes the selected unit shoot it.
# Clicks on spawn points place blips. The dice of shooting and of melee
# are rolled with the buttons of the dice, and every action is also in the
# list of legal actions, which --actions or the A key shows. classes_ui.rl
# and canvas_ui.rl test it in Python and in the browser.
import main
import ui.scene
import direction_pad

# what each square of the map holds: nothing, a wall, a spawn point, an
# open door and a closed door
using Tile = Cell<[
    Face{},
    Face{color: Rgb{70, 70, 80}},
    Face{text: "S", color: Rgb{230, 200, 120}},
    Face{text: "/", color: Rgb{190, 160, 110}},
    Face{text: "#", color: Rgb{140, 100, 60}}
]>

# Translate the clicked square into the spawn point number used by play.
fun spawn_index(Game game, Int x, Int y) -> Int:
    if !game.board.is_spawn_point(x, y):
        return -1
    let i = 0
    while i < 6:
        let sx = -1
        let sy = -1
        game.board.get_spawn_point(i, sx, sy)
        if sx == x and sy == y:
            return i
        i = i + 1
    return -1

fun placement_allowed(Game game, Int x, Int y) -> Bool:
    let i = spawn_index(game, x, y)
    if i < 0:
        return false
    let index : BInt<0, 6>
    index.value = i
    return can game.place_blip(index)

fun place_at(Game game, Int x, Int y) {placement_allowed(game, x, y)}:
    let index : BInt<0, 6>
    index.value = spawn_index(game, x, y)
    game.place_blip(index)

# a unit, by its kind: genestealer, marine or blip
using Piece = Cell<[
    Face{text: "G", color: Rgb{190, 120, 220}},
    Face{text: "M", color: Rgb{110, 150, 240}},
    Face{text: "?", color: Rgb{240, 170, 90}}
]>

# the units over the squares of the map, which are small enough for its
# 28 rows of 29 squares
using Map = Style<
    Sizes{cell: 22, font: 20, gap: 1},
    Layers<Field<"map">, Field<"units">>
>

using Status = Column<
    Titled<"turn ", Field<"turn_count">>,
    Titled<"player ", Field<"current_player">>,
    Titled<"marines killed ", Field<"marine_killed">>,
    Titled<"genestealers killed ", Field<"gsc_killed">>
>

map to_scene:
    Game -> Field<"board">
    # the orders for the selected unit, which action types are only
    # known in maps
    Board -> Row<Map, Column<Status, Column<
            Row<
                Button<"Move", OnClick<GameBeginMove, Selected<"unit">>>,
                Button<"Assault", OnClick<GameAssault, Selected<"unit">>>,
                Button<"Overwatch", OnClick<GameOverwatch, Selected<"unit">>>,
                Button<"Guard", OnClick<GameGuard, Selected<"unit">>>
            >,
            Row<
                Button<"Door", OnClick<GameToggleDoor, Selected<"unit">>>,
                Button<"Clear jam", OnClick<GameClearJamming, Selected<"unit">>>
            >,
            DirectionPad<"Turn", GameTurn, Selected<"unit">>,
            DirectionPad<"Step", GameMove>,
            Row<
                Button<"End move", OnClick<GameEndMove>>,
                Button<"Do nothing", OnClick<GameDoNothing>>,
                Button<"Pass turn", OnClick<GamePassTurn>>,
                Button<"Quit", OnClick<GameQuit>>
            >,
            DicePad<"Roll", GameRollDice>,
            Row<
                Button<"Reroll", OnClick<GameGuardReroll, Constant<1>>>,
                Button<"Keep roll", OnClick<GameGuardReroll, Constant<0>>>
            >,
            Row<
                Button<"Face attacker", OnClick<GameFaceAttacker, Constant<1>>>,
                Button<"Keep facing", OnClick<GameFaceAttacker, Constant<0>>>
            >
        >>>
    Board.map -> Grid2D
    Board.map[Int][Int] -> Tile
    Board.units -> Scatter<"x", "y">
    Unit -> Field<"kind">
    UnitKind -> Piece

map simulation_events:
    for<X, Y> Board.map[Y][X] -> OnClick<Callback<place_at>, X, Y>
    for<I> Game.board.units[I] -> Events<OnClick<Select<"unit">, I>, OnRightClick<GameShoot, Selected<"unit">, I>>
