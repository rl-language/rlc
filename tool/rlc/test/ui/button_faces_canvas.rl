# RUN: rlc %S/button_faces.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.mjs
# RUN: node --check %t.mjs
# RUN: %wasm_build %S/button_faces.rl %t.out %stdlib/learn.rl
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --click DrawCupsButton,1 --print "ui.game.last.value" --print "[...ui.ctx.pictures.loaded.keys()].sort()" --click SlotsCell:2,1 --click SwapSpot:0,1 --print "ui.game.slots.at(2).value" --random 60 | FileCheck %s
# REQUIRES: has_wasm, has_playwright
# UNSUPPORTED: interpret

# The interface of button_faces.rl in headless Chromium.

# CODE: class DrawCupsButton extends FaceButton {
# CODE-NEXT: static children = {{\[\[}}"content", LastPictureOf, "suit"]];
# CODE: action.suit.value = 1;
# CODE-NEXT: return action;
# CODE: class ShoutNoButton extends FaceButton {
# CODE: action.value = 0 !== 0;

# Only the legal buttons are there, and no spot before a slot is selected.
# CHECK: targets 6
# CHECK-NEXT: DrawCupsButton 1
# CHECK-NEXT: RestButton 1
# CHECK-NEXT: ShoutYesButton 1
# CHECK-NEXT: SlotsCell 3
# CHECK-NEXT: legal 6
# CHECK-NEXT: click DrawCupsButton {{[0-9]+}} 1: changed
# CHECK-NEXT: ui.game.last.value = 1
# CHECK-NEXT: = cards/coins.png,cards/cups.png
# CHECK-NEXT: click SlotsCell {{[0-9]+}} 1: changed
# CHECK-NEXT: click SwapSpot {{[0-9]+}} 1: changed
# CHECK-NEXT: ui.game.slots.at(2).value = 0
# CHECK-NOT: FAIL
# CHECK: random clicks 60
# CHECK-NEXT: page errors 0
