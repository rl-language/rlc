# RUN: rlc %S/harbor_ui.rl %stdlib/ui/canvas_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.mjs
# RUN: node --check %t.mjs
# RUN: %wasm_build %S/harbor_ui.rl %t.out %stdlib/learn.rl -i %S
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --viewer 0 --assets %S --pixel 9,9 --click SailSpot:0,1 --print "ui.game.board.ships.at(0).place.value" --print "ui.game.board.current" --click PostSpot:0,1 --print "ui.game.board.guards.at(0).posted" --random 30 | FileCheck %s
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --program 1 --pixel 12,12 --click SailSpot:0,1 --print "ui.game.board.current" | FileCheck %s --check-prefix=PROGRAM
# REQUIRES: has_wasm, has_playwright
# UNSUPPORTED: interpret

# The interface of harbor.rl in headless Chromium, where the die, here
# always a 4, rolls by itself.

# CODE: class SailSpot extends Spot {
# CODE-NEXT: static content = [GameSailRing, ""];
# CODE: return [call(state, "place_x", this.choices[0]), call(state, "place_y", this.choices[0])];
# CODE: static values = {{\[\[}}0, 2], [0, 10]];

# CHECK: targets 10
# CHECK-NEXT: PostSpot 6
# CHECK-NEXT: SailSpot 3
# CHECK-NEXT: WaitButton 1
# CHECK-NEXT: legal 10
# CHECK-NEXT: pixel 9,9 is 158,196,214
# CHECK-NEXT: click SailSpot 0 1: changed
# CHECK-NEXT: ui.game.board.ships.at(0).place.value = 1
# CHECK-NEXT: ui.game.board.current = 1
# CHECK-NEXT: click PostSpot {{[0-9]+}} 1: changed
# CHECK-NEXT: ui.game.board.guards.at(0).posted = true
# CHECK-NEXT: random clicks 30
# CHECK-NEXT: page errors 0

# Without the pictures there are boxes, and the program plays its turn.
# PROGRAM: pixel 12,12 is 220,220,220
# PROGRAM-NEXT: click SailSpot 0 1: changed
# PROGRAM-NEXT: ui.game.board.current = 0
# PROGRAM-NEXT: page errors 0
