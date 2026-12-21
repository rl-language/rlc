# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib -i %S/.. --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: rlc %s -i %stdlib -i %S/.. --format > %t.rl
# RUN: rlc %t.rl -i %stdlib -i %S/.. --format | diff %t.rl -
# RUN: python %S/click_test.py %pyscript %s %stdlib %S/..
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

import tic_tac_toe
import ui.scene

using Mark = Cell<[Face{}, Face{text: "X", color: red}, Face{text: "O", color: blue}]>
using Turn = Label<Text{prefix: "player ", method: "current_player"}>

map to_scene:
    Game.board -> Column<Turn, Field<"slots">>
    Game.board.slots -> Grid2D
    Game.board.slots[Int][Int] -> Mark

map simulation_events:
    for<X, Y> Game.board.slots[Y][X] -> OnClick<GameMark, X, Y>

# CHECK: Grid(1, 3, lambda: Grid(3, 3, lambda: Interactive(Cell.of(
# CHECK-SAME: Click(1, "GameMark", (Binding((ReadIndex(1),)), Binding((ReadIndex(0),)), ), ((0, 3), (0, 3), )))))
