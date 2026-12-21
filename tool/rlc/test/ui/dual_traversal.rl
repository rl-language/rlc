# RUN: not rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib -i %S/.. --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s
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

# The backends read the indices of a widget from its path, and a
# named Index of an enclosing type has none: inspect_scene.rl checks how
# the scene resolves these handlers.
# CHECK: error: use a path capture, as in for<I> Game.units[I], instead of a named Index
