# RUN: %wasm_build %S/tic_tac_toe_ui.rl %t.out -i %S/.. %stdlib/learn.rl %stdlib/ui/canvas_entry.rl --interpret=emit_ui --interpret-output=%t.mjs --export-only=play
# RUN: rlc %S/tic_tac_toe_ui.rl %stdlib/ui/canvas_entry.rl -i %stdlib -i %S/.. --interpret=emit_ui -o %t.apart.mjs
# RUN: diff %t.mjs %t.apart.mjs
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --click 5,1 --print "ui.game.board.slots.at(1).at(2).value" --click 5,1 --refused --random 8 --print "ui.game.is_done()" | FileCheck %s
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --print "typeof ui.state.rl.enumerate(new ui.state.rl.AnyGameAction()).get(0)" | FileCheck %s --check-prefix=CALLS
# RUN: python %S/runtime_functions.py %stdlib/ui
# REQUIRES: has_wasm, has_playwright
# UNSUPPORTED: interpret

# The interface of tic_tac_toe_ui.rl and the game, compiled in one run in which
# only play was asked for. What the interface calls is kept too.

# CHECK: click {{.*}} 5 1: changed
# CHECK-NEXT: ui.game.board.slots.at(1).at(2).value = 1
# CHECK: ui.game.is_done() = true
# CHECK: page errors 0

# CALLS: = object
