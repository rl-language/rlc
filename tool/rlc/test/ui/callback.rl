# RUN: python %S/click_test.py %pyscript %s %stdlib %S/..
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

import tic_tac_toe
import ui.scene

# Use a function directly on a widget, without a map events declaration.
fun click_tile(Game game, Int row, Int col) {game.score == 10}:
    game.score = 10 * row + col

using X = Index<"col">
using Y = Index<"row">
using click_tile = Callback<"click_tile">
using Tile = Cell<[Face{}, Face{"X"}, Face{"O"}]>
using Clickable = WithEvents<Tile, OnRightClick<click_tile, Y, X>>

map to_scene:
    Game -> Field<"board">
    Board -> Field<"slots">
    BInt<0, 3>[9] -> Grid<3, X, Y, Clickable>
