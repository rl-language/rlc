# RUN: rlc %S/reserved_names.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: node --check %t.mjs
# RUN: %wasm_build %S/reserved_names.rl %t.out %stdlib/learn.rl
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --click ExceptInOrderSwitch:5,1 --print "ui.game.except.in_order.at(1).at(2).value" --click AddButton,1 --print "ui.game.except.then_" --print "ui.game.except.with()" --random 40 | FileCheck %s
# REQUIRES: has_wasm, has_playwright
# UNSUPPORTED: interpret

# The interface of reserved_names.rl in headless Chromium.

# CHECK: click ExceptInOrderSwitch {{.*}}: changed
# CHECK-NEXT: ui.game.except.in_order.at(1).at(2).value = 1
# CHECK-NEXT: click AddButton {{.*}}: changed
# CHECK-NEXT: ui.game.except.then_ = 20
# CHECK-NEXT: ui.game.except.with() = 21
# CHECK-NOT: FAIL
# CHECK: random clicks 40
# CHECK-NEXT: page errors 0
