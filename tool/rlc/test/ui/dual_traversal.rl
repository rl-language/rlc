# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib -i %S/.. --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: python %S/click_test.py %pyscript %s %stdlib %S/..
# REQUIRES: has_pygame
# RUN: rlc %s -i %stdlib -i %S/.. --format > %t.rl
# RUN: rlc %t.rl -i %stdlib -i %S/.. --format | diff %t.rl -
# UNSUPPORTED: interpret

import tic_tac_toe
import ui.scene

using X = Index<"x">
using Y = Index<"y">
using Mark = Cell<[Face{}, Face{text: "X"}, Face{text: "O"}]>

# The board event arrives before the grid introduces its bindings.
# The explicit grid and cell must still enter their simulation nodes.
map to_scene:
    Game -> Field<"board">
    Board -> Column<Label<Text{}>, Field<"slots", Grid<1, Y, Grid<3, X, Mark>>>>

map simulation_events:
    Board -> OnClick<GameMark, X, Y>
    BInt<0, 3> -> OnRightClick<GameMark, Y, X>

# CHECK: Grid(1, 3, lambda i0: Grid(3, 3, lambda i1: Interactive(Cell.of(
# CHECK-SAME: Click(3, "GameMark", (i0, i1, )
# CHECK-SAME: Click(1, "GameMark", (i1, i0, )
