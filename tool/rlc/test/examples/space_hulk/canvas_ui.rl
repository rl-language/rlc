# RUN: rlc %S/ui.rl %stdlib/ui/canvas_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.mjs 2>/dev/null
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.mjs
# RUN: node --check %t.mjs
# RUN: %wasm_build %S/ui.rl %t.out %stdlib/learn.rl -i %S 2>/dev/null
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --actions --no-chance --click ActionItem:0,1 --click ActionItem:0,1 --click TurnUpButton,1 --click BoardUnitsKindCell:0,1 --print "JSON.stringify(ui.state.selection)" --click TurnUpButton,1 --click BoardUnitsKindCell:0,1 --print "JSON.stringify(ui.state.selection)" --refused --random 150 | FileCheck %s
# REQUIRES: has_wasm, has_playwright
# UNSUPPORTED: interpret

# The interface of ui.rl as JavaScript classes, drawn on a canvas in
# headless Chromium with the list of legal actions beside it, which needs
# the game built with stdlib/learn.rl. Two blips are placed from the list,
# then a turn is refused until a unit is selected, after which it turns
# the selected unit. Clicking the unit again clears the selection.

# CODE: as_text, as_number, items, call, pixel, callback, resultOf, select, look, selected,
# CODE: // Game.board.map[i0][i1]: Cell
# CODE-NEXT: class BoardMapCell extends Cell {
# CODE: static buttons = [1];
# CODE-EMPTY:
# CODE-NEXT:   action(state, button) {
# CODE-NEXT:     if (button === 1) {
# CODE-NEXT:       const index = call(state, "spawn_index", this.indices[1], this.indices[0]);
# CODE-NEXT:       if (index === null) return null;
# CODE: class BoardMapGrid2D extends Grid {
# CODE-NEXT:   static columns = 1;
# CODE-NEXT:   static count = 28;
# CODE-LABEL: class BoardUnitsKindCell extends Cell {
# CODE: static buttons = [1, 3];
# CODE: if (button === 1) {
# CODE-NEXT: return select(state, "unit", this.indices[0]);
# CODE: const unit_id2 = selected(state, "unit");
# CODE-NEXT: if (unit_id2 === null) return null;
# CODE: const action = new state.rl.GameShoot();
# CODE: is_selected(state) {
# CODE-NEXT: return selected(state, "unit") === this.indices[0];

# CODE: class BoardUnitsScatter extends Scatter {
# CODE-NEXT:   static x = "x";
# CODE-NEXT:   static y = "y";
# CODE-NEXT:   static item = [BoardUnitsKindCell, "kind"];
# CODE: class BoardTurnCountTitled extends Titled {
# CODE-NEXT:   static title = "turn_count: ";
# CODE-NEXT:   static child = [Label, "turn_count.value"];

# CODE-LABEL: class TurnUpButton extends Button {
# CODE: const id = selected(state, "unit");
# CODE: const direction = 2;
# CODE: const action = new state.rl.GameTurn();
# CODE-LABEL: class BoardActionButtons3 extends Row {
# CODE-NEXT: static children = [
# CODE-NEXT: ["turn_left", TurnLeftButton, ""],
# CODE-NEXT: ["turn_right", TurnRightButton, ""],

# CODE-LABEL: class GuardRerollNoButton extends Button {
# CODE: const do_it = 0;
# CODE: action.do_it = do_it !== 0;

# CHECK: targets
# CHECK: ActionItem 6
# CHECK: BoardUnitsKindCell 5
# CHECK: QuitButton 1
# CHECK: click ActionItem {{[0-9]+}} 1: changed
# CHECK-NEXT: click ActionItem {{[0-9]+}} 1: changed
# CHECK-NEXT: click TurnUpButton {{[0-9]+}} 1: unchanged
# CHECK-NEXT: click BoardUnitsKindCell {{[0-9]+}} 1: changed
# CHECK-NEXT: JSON.stringify(ui.state.selection) = {"unit":0}
# CHECK-NEXT: click TurnUpButton {{[0-9]+}} 1: changed
# CHECK-NEXT: click BoardUnitsKindCell {{[0-9]+}} 1: changed
# CHECK-NEXT: JSON.stringify(ui.state.selection) = {}
# CHECK-NEXT: refused
# CHECK-NOT: FAIL
# CHECK: random clicks 150
# CHECK-NEXT: page errors 0
# CODE: export class Scene extends Root {
