# RUN: rlc %S/tic_tac_toe_ui.rl -i %stdlib -i %S/.. --interpret=canvas_editor -o %t.mjs
# RUN: FileCheck %s --input-file %t.mjs
# RUN: rlc %S/action_buttons.rl -i %stdlib -i %S/.. --interpret=canvas_editor -o %t2.mjs
# RUN: FileCheck %s --check-prefix=BUTTON --input-file %t2.mjs
# RUN: node %S/canvas_sources.cjs %stdlib/ui/canvas/base.mjs
# REQUIRES: has_wasm
# UNSUPPORTED: interpret

# Each use of a widget in the JavaScript classes names its rules.

# CHECK: import { located as _located, locatedButton as _action_button } from "./base.mjs";
# CHECK: _located({{[A-Za-z0-9]+}}, "Game.board.slots[i0][i1]", "{{.*}}tic_tac_toe_ui.rl:{{[0-9]+:[0-9]+}}", [1, "{{.*}}tic_tac_toe_ui.rl:{{[0-9]+:[0-9]+}}"])
# BUTTON: _action_button({{[A-Za-z0-9]+}}, "ActionButtons", "GameTurnTo", "{{.*}}action_buttons.rl:{{[0-9]+:[0-9]+}}")
