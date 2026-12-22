# RUN: rlc %S/action_buttons.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.mjs
# RUN: node --check %t.mjs
# RUN: %wasm_build %S/action_buttons.rl %t.out %stdlib/learn.rl
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --click TurnToRightButton,1 --print "ui.game.side.value" --click TurnToRightButton,1 --click HealButton,1 --click PaintDeepBlueButton,1 --print "ui.game.total" --click SlotsCell:0,3 --print "ui.game.slots.at(2).value" --random 60 | FileCheck %s
# REQUIRES: has_wasm, has_playwright
# UNSUPPORTED: interpret

# The interface of action_buttons.rl in headless Chromium.

# CODE-LABEL: class TurnToRightButton extends Button {
# CODE: const new_side = 1;
# CODE: action.new_side.value = new_side;
# CODE: const slot = call(state, "mirrored", call(state, "increased", this.indices[0]), 1);
# CODE-NEXT: if (slot === null) return null;

# CHECK: click TurnToRightButton {{[0-9]+}} 1: changed
# CHECK-NEXT: ui.game.side.value = 1
# CHECK-NEXT: click TurnToRightButton {{[0-9]+}} 1: unchanged
# CHECK-NEXT: click HealButton {{[0-9]+}} 1: changed
# CHECK-NEXT: click PaintDeepBlueButton {{[0-9]+}} 1: changed
# CHECK-NEXT: ui.game.total = 8
# CHECK-NEXT: click SlotsCell {{[0-9]+}} 3: changed
# CHECK-NEXT: ui.game.slots.at(2).value = 1
# CHECK-NOT: FAIL
# CHECK: random clicks 60
# CHECK-NEXT: page errors 0
