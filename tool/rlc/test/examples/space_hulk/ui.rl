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
# A click on a unit selects it, and the orders act on the selected unit. A
# right click on a unit makes the selected unit shoot it. Clicks on spawn
# points place blips. The dice of shooting and of melee are rolled with the
# buttons of the dice, and every action is also in the list of legal
# actions, which --actions or the A key shows. classes_ui.rl and
# canvas_ui.rl test it in Python and in the browser.
import main
import ui.scene

# what each square of the map holds: nothing, a wall, a spawn point, an
# open door and a closed door
using Tile = Switch<
    Square<Style{}>,
    Square<Style{color: Rgb{70, 70, 80}}>,
    Square<Style{text: "S", color: Rgb{230, 200, 120}}>,
    Square<Style{text: "/", color: Rgb{190, 160, 110}}>,
    Square<Style{text: "#", color: Rgb{140, 100, 60}}>
>

# The number play gives to the spawn point on a square of the map, or -1.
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

# a unit, by its kind: genestealer, marine or blip
using Piece = Switch<
    Square<Style{text: "G", color: Rgb{190, 120, 220}}>,
    Square<Style{text: "M", color: Rgb{110, 150, 240}}>,
    Square<Style{text: "?", color: Rgb{240, 170, 90}}>
>

# the units over the squares of the map, which are small enough for its
# 28 rows of 29 squares
using Map = WithSizes<
    Sizes{square: 22, font: 20, gap: 1},
    Layers<Field<Board.map>, Field<Board.units>>
>

# All the units, in rows. Blips can be placed on the same spawn point, and then the map
# only shows the last one.
using AllUnits = WithSizes<
    Sizes{square: 22, font: 20, gap: 1},
    Wrap<500, Field<Board.units, List>>
>

# the state of the game and the orders for the selected unit
using Controls = Column<
    NamedFields<Board.turn_count, Board.current_player, Board.marine_killed, Board.gsc_killed>,
    AllUnits,
    ActionButtons<GameBeginMove, GameAssault, GameOverwatch, GameGuard>,
    ActionButtons<GameToggleDoor, GameClearJamming>,
    ActionButtons<GameTurn>,
    ActionButtons<GameMove>,
    ActionButtons<GameEndMove, GameDoNothing, GamePassTurn, GameQuit>,
    ActionButtons<GameRollDice>,
    ActionButtons<GameGuardReroll, GameFaceAttacker>
>

map argument:
    UnitArgType -> Selected<"unit">

map to_scene:
    Game -> Field<Game.board>
    Board -> Row<Map, Controls>
    Board.map -> Grid2D
    Board.map[Int][Int] -> Tile
    Board.units -> Scatter<Unit.x, Unit.y>
    Unit -> Field<Unit.kind>
    UnitKind -> Piece

map simulation_events:
    for<X, Y> Board.map[Y][X] -> OnClick<GamePlaceBlip, Call<spawn_index, X, Y>>
    for<I> Game.board.units[I] -> Events<OnClick<Select<"unit">, I>, OnRightClick<GameShoot, Selected<"unit">, I>>
