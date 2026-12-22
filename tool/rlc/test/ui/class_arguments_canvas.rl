# RUN: rlc %S/class_arguments.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.mjs
# RUN: node --check %t.mjs
# RUN: %wasm_build %S/class_arguments.rl %t.out %stdlib/learn.rl
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --click SquaresCell:6,1 --click SquaresCell:6,1 --print "ui.game.squares.at(1).at(2).value" --click UnitsModelsCell:2,1 --print "ui.game.units.at(1).models.at(0).value" --click CommandYesButton,1 --print "ui.game.tally.score_" --print "(import('./base.mjs').then((base) => { window.base = base; }), 0)" --print "base.reader('tally.score')(ui.game)" --random 60 | FileCheck %s
# REQUIRES: has_wasm, has_playwright
# UNSUPPORTED: interpret

# The interface of class_arguments.rl in headless Chromium.

# CODE-LABEL: class SquaresCell extends Cell {
# CODE: click0(state, button) {
# CODE: const where_x = this.indices[1];
# CODE: action.where.x.value = where_x;
# CODE-NEXT: action.where.y.value = where_y;
# CODE: click1(state, button) {
# CODE: return this.first_legal(state, this.click0(state, button), this.click1(state, button));
# CODE: action.order.fast = order_fast !== 0;
# CODE: return pixel(state, "model_at", this.indices[0], i);

# A click on a square deploys and the next one moves.
# CHECK: click SquaresCell {{.*}}: changed
# CHECK-NEXT: click SquaresCell {{.*}}: changed
# CHECK-NEXT: ui.game.squares.at(1).at(2).value = 2
# CHECK-NEXT: click UnitsModelsCell {{.*}}: changed
# CHECK-NEXT: ui.game.units.at(1).models.at(0).value = 1
# CHECK-NEXT: click CommandYesButton {{.*}}: changed
# CHECK-NEXT: ui.game.tally.score_ = 1
# CHECK-NEXT: = 0
# CHECK-NEXT: base.reader('tally.score')(ui.game) = 1
# CHECK-NOT: FAIL
# CHECK: random clicks 60
# CHECK-NEXT: page errors 0
