# RUN: python %S/click_test.py %pyscript %s %stdlib %S/..
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

import tic_tac_toe
import ui.scene

# Use a function directly on a widget, without a map events declaration.
fun click_tile(Game game, Int row, Int col) {game.score == 10}:
    game.score = 10 * row + col

using Tile = Cell<[Face{}, Face{"X"}, Face{"O"}]>

map to_scene:
    Game -> Field<"board">
    Board -> Field<"slots">
    Board.slots -> Grid2D
    for<X, Y> Board.slots[Y][X] -> WithEvents<Tile, OnRightClick<Callback<click_tile>, Y, X>>
