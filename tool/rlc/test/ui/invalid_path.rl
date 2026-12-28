# RUN: not rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s
# RUN: not rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs 2>&1 | FileCheck %s
# UNSUPPORTED: interpret

import ui.scene
import action

cls Score:
    Int value

cls Turn:
    Int value

@classes
act play() -> Game:
    frm score : Score
    act finish()

# A matching field name on a different owner must not silently succeed.
map to_scene:
    Score -> Field<Turn.value>

# CHECK: error: field path must start at the shown type Score
