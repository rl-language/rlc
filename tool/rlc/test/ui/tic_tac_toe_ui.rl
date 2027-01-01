# RUN: rlc %s -i %stdlib -i %S/.. --format > %t.rl
# RUN: rlc %t.rl -i %stdlib -i %S/.. --format | diff %t.rl -
# RUN: python %S/click_test.py %pyscript %s %stdlib %S/..
# RUN: python %S/watch_test.py %pyscript %s %stdlib %S/..
# RUN: python %S/editor_test.py %pyscript %s %stdlib %S/..
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

import tic_tac_toe
import ui.scene

using Mark = Switch<
    Square<Style{}>,
    Square<Style{text: "X", color: red}>,
    Square<Style{text: "O", color: blue}>
>
using Turn = Computed<Board::current_player, Label<Text{prefix: "player "}>>

map to_scene:
    Game.board -> Column<Turn, Field<Board.slots>>
    Game.board.slots -> Grid2D
    Game.board.slots[Int][Int] -> Mark

map simulation_events:
    for<X, Y> Game.board.slots[Y][X] -> OnClick<GameMark, X, Y>

