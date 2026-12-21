# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib -i %S/.. --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: rlc %s -i %stdlib -i %S/.. --interpret=check_paths -o %t
# RUN: rlc %s -i %stdlib -i %S/.. --format > %t.rl
# RUN: rlc %t.rl -i %stdlib -i %S/.. --format | diff %t.rl -
# UNSUPPORTED: interpret

import tic_tac_toe
import ui.inspect

using Mark = Cell<[Face{}, Face{"X"}, Face{"O"}]>

map to_scene:
    Game -> Field<"board">
    Board -> Field<"slots">
    Board.slots -> Grid<9>
    Game.board.slots -> Grid2D
    for<I> Board.slots[I][Int] -> Mark

map simulation_events:
    for<I> Game.board.slots[I][Int] -> OnClick<GameMark, I, Constant<0>>

# CHECK-LABEL: class BoardSlotsCell(Cell):
# CHECK: x = self.indices[0]
# CHECK: y = 0
# CHECK: action = state.module.GameMark()
# CHECK-LABEL: class Scene(Root):
# CHECK-NEXT: child = (BoardSlotsGrid2D, "board.slots")

fun check_paths() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 1, "expected the cell handler")
    let term = targets.get(0).clicks.get(0).arguments.get(0).terms.get(0)
    assert(term.path_index and term.position == 0, "missing row index")
    return 0
