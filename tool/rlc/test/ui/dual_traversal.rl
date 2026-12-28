# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib -i %S/.. --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: rlc %s -i %stdlib -i %S/.. --format > %t.rl
# RUN: rlc %t.rl -i %stdlib -i %S/.. --format | diff %t.rl -
# UNSUPPORTED: interpret

import tic_tac_toe
import ui.scene

using Mark = Switch<Square<Style{}>, Square<Style{text: "X"}>, Square<Style{text: "O"}>>

# The positions of the row and of the column around a cell.
using Row0 = PathIndex<Int, 0>
using Column1 = PathIndex<Int, 1>

# The rule of the board gives its click to the cells, which add their own. The
# grids and the cell are written here instead of in rules for their types.
map to_scene:
    Game -> Field<Game.board>
    Board -> Column<Label<Text{}>, Field<Board.slots, Grid<1, Grid<3, Mark>>>>

map simulation_events:
    Board -> OnClick<GameMark, Column1, Row0>
    BInt<0, 3> -> OnRightClick<GameMark, Row0, Column1>

# CHECK-LABEL: class BoardSlotsSwitch(Switch):
# CHECK: buttons = (3, 1)
# CHECK: if button == 3:
# CHECK-NEXT: x = self.indices[0]
# CHECK: if button == 1:
# CHECK-NEXT: x = self.indices[1]
