# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib -i %S/.. --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.mjs
# RUN: node --check %t.mjs
# RUN: %wasm_build %s %t.out -i %S/..
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --click 5,1 --print "ui.game.board.slots.at(1).at(2).value" --click 5,1 --refused --print "ui.game.score" | FileCheck %s
# REQUIRES: has_wasm, has_playwright
# UNSUPPORTED: interpret

# A click on the action that a function returns, in the browser.

import tic_tac_toe
import ui.scene

fun mark_tile(Game game, Int row, Int col) -> AnyGameAction { row < 3 }:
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
    for<X, Y> Board.slots[Y][X] -> WithEvents<Tile, OnClick<ActionFrom<mark_tile>, Y, X>>

# CODE: return resultOf(state, "mark_tile", this.indices[0], this.indices[1]);

# CHECK: 1
# CHECK: 9
