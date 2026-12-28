# RUN: python %S/click_test.py %pyscript %s %stdlib %S/..
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

import tic_tac_toe
import ui.scene

# Use a function directly on a widget, without a map events declaration. The
# runtime applies the action that it returns, when it is legal.
fun mark_tile(Game game, Int row, Int col) -> AnyGameAction:
    let mark : GameMark
    mark.x = col
    mark.y = row
    let chosen : AnyGameAction
    chosen = mark
    return chosen

using Tile = Switch<Square<Style{}>, Square<Style{"X"}>, Square<Style{"O"}>>

map to_scene:
    Game -> Field<Game.board>
    Board -> Field<Board.slots>
    Board.slots -> Grid2D
    for<X, Y> Board.slots[Y][X] -> WithEvents<Tile, OnRightClick<ActionFrom<mark_tile>, Y, X>>
