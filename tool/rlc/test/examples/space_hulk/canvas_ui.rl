# RUN: rlc %S/ui.rl %stdlib/ui/canvas_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.mjs 2>/dev/null
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.mjs
# RUN: node --check %t.mjs
# RUN: %wasm_build %S/ui.rl %t.out -i %S 2>/dev/null
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --random 60 --refused | FileCheck %s
# REQUIRES: has_wasm, has_playwright
# UNSUPPORTED: interpret

# The interface of ui.rl as JavaScript classes, drawn on a canvas in
# headless Chromium and played with the mouse: placing blips with clicks on
# the map, moving and assaulting with clicks on the units, and the buttons.

# CODE: // Game.board.map[i0][i1]: Cell
# CODE-NEXT: class BoardMapCell extends Cell {
# CODE: static buttons = [1];
# CODE-EMPTY:
# CODE-NEXT:   action(state, button) {
# CODE-NEXT:     if (button === 1) {
# CODE-NEXT:       return callback(state, "place_at", this.indices[1], this.indices[0]);
# CODE: class BoardMapGrid2D extends Grid {
# CODE-NEXT:   static columns = 1;
# CODE-NEXT:   static count = 28;
# CODE: // Game.board.units[i0].kind: Cell
# CODE-NEXT: class BoardUnitsKindCell extends Cell {
# CODE: static buttons = [1, 3];
# CODE: const action = new state.rl.GameBeginMove();
# CODE-NEXT: action.unit_id.value = unit_id;
# CODE: if (button === 3) {
# CODE: const action = new state.rl.GameAssault();
# CODE: class BoardUnitsScatter extends Scatter {
# CODE-NEXT:   static x = "x";
# CODE-NEXT:   static y = "y";
# CODE-NEXT:   static item = [BoardUnitsKindCell, "kind"];
# CODE: class BoardStyle extends Styled {
# CODE-NEXT:   static style = { cell_size: 22, font_size: 20, gap: 1 };
# CODE: class TurnTitled extends Titled {
# CODE-NEXT:   static title = "turn ";
# CODE-NEXT:   static child = [IntLabel, "turn_count.value"];
# CODE: class EndMoveButton extends Button {
# CODE-NEXT:   static title = "End move";
# CODE: const action = new state.rl.GameEndMove();
# CODE: export class Scene extends Root {
# CODE-NEXT:   static child = [BoardRow, "board"];

# CHECK: targets 820
# CHECK-NEXT:   BoardMapCell 812
# CHECK-NEXT:   BoardUnitsKindCell 5
# CHECK-NEXT:   DoNothingButton 1
# CHECK-NEXT:   EndMoveButton 1
# CHECK-NEXT:   PassTurnButton 1
# CHECK-NEXT: legal 6
# CHECK-NEXT: random clicks 60
# CHECK-NEXT: refused
# CHECK-NEXT: page errors 0
