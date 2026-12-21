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
    Board -> Row<Map, Status>
    BInt<0, 5>[29][28] -> Grid<1, Grid<29, Tile>>
    BoundedVector<Unit, 27> -> Scatter<"x", "y">
    Unit -> Field<"kind">
    UnitKind -> Piece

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
# CHECK-NEXT: Field("map", Grid(1, 28, lambda: Grid(29, 29, lambda: Cell.of([("", None), ("", (70, 70, 80)), ("S", (230, 200, 120)), ("/", (190, 160, 110)), ("#", (140, 100, 60))])))),
# CHECK-NEXT: Field("units", Scatter("x", "y", lambda: Field("kind", Cell.of([("G", (190, 120, 220)), ("M", (110, 150, 240)), ("?", (240, 170, 90))])))),
# CHECK-NEXT: ), cell=22, font=20, gap=1),
# CHECK-NEXT: Column(
# CHECK-NEXT: Titled("turn ", Field("turn_count", Field("value", Label()))),
