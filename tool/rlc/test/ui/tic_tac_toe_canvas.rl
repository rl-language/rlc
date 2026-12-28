# RUN: rlc %S/tic_tac_toe_ui.rl %stdlib/ui/canvas_entry.rl -i %stdlib -i %S/.. --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.mjs
# RUN: node --check %t.mjs
# RUN: %wasm_build %S/tic_tac_toe_ui.rl %t.out -i %S/..
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --click 5,1 --print "ui.game.board.slots.at(1).at(2).value" --click 5,1 --refused --random 8 --print "ui.game.is_done()" | FileCheck %s
# REQUIRES: has_wasm, has_playwright
# UNSUPPORTED: interpret

# The interface of tic_tac_toe_ui.rl as JavaScript classes, drawn on a
# canvas in headless Chromium and clicked with the mouse.

# CODE: import {
# CODE: } from "./base.mjs";
# CODE: // Int: Label
# CODE-NEXT: class IntLabel extends Label {
# CODE-NEXT:   text(value) {
# CODE-NEXT:     return "player " + as_text(value) + "";
# CODE: function = ["current_player", "can_current_player"]
# CODE: class BoardSlotsSquare extends Square {
# CODE-NEXT:   static text = "X";
# CODE-NEXT:   static color = "red";
# CODE: // Game.board.slots[i0][i1]: Switch
# CODE-NEXT: class BoardSlotsSwitch extends Switch {
# CODE: ["square_2", BoardSlotsSquare2, ""],
# CODE-NEXT:   ];
# CODE-EMPTY:
# CODE-NEXT:   static buttons = [1];
# CODE-EMPTY:
# CODE-NEXT:   action(state, button) {
# CODE-NEXT:     if (button === 1) {
# CODE-NEXT:       const x = this.indices[1];
# CODE-NEXT:       if (!(0 <= x && x < 3)) return null;
# CODE-NEXT:       const y = this.indices[0];
# CODE-NEXT:       if (!(0 <= y && y < 3)) return null;
# CODE-NEXT:       const action = new state.rl.GameMark();
# CODE-NEXT:       action.x.value = x;
# CODE-NEXT:       action.y.value = y;
# CODE-NEXT:       return action;
# CODE-NEXT:     }
# CODE-NEXT:     return null;
# CODE-NEXT:   }
# CODE-NEXT: }
# CODE: class BoardSlotsGrid2D extends Grid {
# CODE-NEXT:   static columns = 1;
# CODE-NEXT:   static count = 3;
# CODE-NEXT:   static item = [BoardSlotsGrid, ""];
# CODE: class BoardColumn extends Column {
# CODE-NEXT:   static children = [
# CODE-NEXT:     ["computed", BoardComputed, ""],
# CODE-NEXT:     ["slots", BoardSlotsGrid2D, "slots"],
# CODE-NEXT:   ];
# CODE: static child = [Label, "score"];
# CODE: export class Scene extends Root {
# CODE-NEXT:   static child = [GameFields, ""];
# CODE: export const build = Scene;

# CHECK: targets 9
# CHECK-NEXT:   BoardSlotsSwitch 9
# CHECK-NEXT: legal 9
# CHECK-NEXT: click BoardSlotsSwitch 5 1: changed
# CHECK-NEXT: ui.game.board.slots.at(1).at(2).value = 1
# CHECK-NEXT: click BoardSlotsSwitch 5 1: unchanged
# CHECK-NEXT: refused BoardSlotsSwitch 1
# CHECK-NEXT: random clicks
# CHECK-NEXT: ui.game.is_done() = true
# CHECK-NEXT: page errors 0
