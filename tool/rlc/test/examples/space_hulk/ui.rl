# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=TREE
# RUN: FileCheck %s --input-file %t.py
# RUN: env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %s -i %S --stdlib %stdlib --rlc rlc --frames 40 --move-every 1 --fps 1000 --seed 4
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# The pygame interface of space hulk: the map with the units drawn over
# it, and the state of the game beside it. Run it with
#
#     rlc-pygame tool/rlc/test/examples/space_hulk/ui.rl -i tool/rlc/test/examples/space_hulk
import main
import ui.scene

# what each square of the map holds: nothing, a wall, a spawn point, an
# open door and a closed door
using Tile = Cell<[
    Face{},
    Face{color: Rgb{70, 70, 80}},
    Face{text: "S", color: Rgb{230, 200, 120}},
    Face{text: "/", color: Rgb{190, 160, 110}},
    Face{text: "#", color: Rgb{140, 100, 60}}
]>

using UnitId = Index<"unit_id">
using MapRow = Index<"row">
using MapColumn = Index<"column">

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
    Titled<"genestealers killed ", Field<"gsc_killed">>,
    Button<"End move">,
    Button<"Do nothing">,
    Button<"Pass turn">
>

map to_scene:
    Game -> Field<"board">
    Board -> Row<Map, Status>
    Board.map -> Grid<1, MapRow, Grid<29, MapColumn, Tile>>
    Board.units -> Scatter<"x", "y", UnitId>
    Unit -> Field<"kind">
    UnitKind -> Piece

map events:
    Tile -> OnClick<Callback<place_at>, MapColumn, MapRow>
    Button<"End move"> -> OnClick<GameEndMove>
    Button<"Do nothing"> -> OnClick<GameDoNothing>
    Button<"Pass turn"> -> OnClick<GamePassTurn>
    Piece -> OnRightClick<GameAssault, UnitId>

map simulation_events:
    for<I> Game.board.units[I] -> OnClick<GameBeginMove, I>

fun show() -> Int:
    static_print(type to_scene(Board))
    return 0

# TREE: remark: Row<
# TREE-NEXT: {{^}}    Style<
# TREE-NEXT: {{^}}        Sizes{cell: 22, font: 20, gap: 1},
# TREE-NEXT: {{^}}        Layers<Field<"map">, Field<"units">>
# TREE-NEXT: {{^}}    >,
# TREE-NEXT: {{^}}    Column<

# CHECK: Field("board", Row(
# CHECK-NEXT: Style(Layers(
# CHECK-NEXT: Field("map", Grid(1, 28, lambda i0: Grid(29, 29, lambda i1: Interactive(Cell.of(
# CHECK-SAME: Click(1, "place_at", (i1, i0, ))
# CHECK-NEXT: Field("units", Scatter("x", "y", lambda i0: Field("kind", Interactive(Cell.of(
# CHECK-SAME: Click(3, "GameAssault", (i0, )
# CHECK-SAME: Click(1, "GameBeginMove", (Binding((ReadIndex(0),)), )
# CHECK-SAME: bindings=1)),
# CHECK-NEXT: ), cell=22, font=20, gap=1),
# CHECK-NEXT: Column(
# CHECK-NEXT: Titled("turn ", Field("turn_count", Field("value", Label()))),
