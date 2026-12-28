# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib -i %S/.. --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: rlc %s -i %stdlib -i %S/.. --interpret=check_paths -o %t
# RUN: rlc %s -i %stdlib -i %S/.. --format > %t.rl
# RUN: rlc %t.rl -i %stdlib -i %S -i %S/.. --format | diff %t.rl -
# UNSUPPORTED: interpret

import tic_tac_toe
import scene_targets

using Mark = Switch<Square<Style{}>, Square<Style{"X"}>, Square<Style{"O"}>>

map to_scene:
    Game -> Field<Game.board>
    Board -> Field<Board.slots>
    Board.slots -> Grid<9>
    Game.board.slots -> Grid2D
    for<I> Board.slots[I][Int] -> Mark

map simulation_events:
    for<I> Game.board.slots[I][Int] -> OnClick<GameMark, I, Constant<0>>

# CHECK-LABEL: class BoardSlotsSwitch(Switch):
# CHECK: x = self.indices[0]
# CHECK: y = 0
# CHECK: action = state.module.GameMark()
# CHECK-LABEL: class Scene(Root):
# CHECK-NEXT: child = (BoardSlotsGrid2D, "board.slots")

fun check_paths() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 1, "expected the cell handler")
    assert(targets.get(0).clicks.get(0).arguments.get(0).code == "self.indices[0]", "missing row index")
    return 0
