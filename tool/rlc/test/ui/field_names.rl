# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --input-file %t.mjs
# RUN: python %S/classes_drive.py %pyscript %s %stdlib . --random 30 | FileCheck %s --check-prefix=PLAY
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# Fields of the game called as what the widgets use themselves.
import ui.scene
import action

@classes
act play() -> Game:
    frm place = 0
    frm draw = 0
    frm measure = 0
    frm action = 0
    frm nodes = 0
    frm indices = 0
    frm shown = 0
    frm sizes = 0
    frm gap = 0
    frm rect = 0
    frm buttons = 0
    frm children = 0
    frm is_selected = 0
    frm constructor = 0
    frm left = 1000
    while left != 0:
        left = left - 1
        act add(BInt<1, 3> amount)
        place = place + amount.value

map to_scene:
    Game -> Column<Fields<Label<Text{}>>, ActionButtons<GameAdd>>

# CHECK: ["place", 

# PLAY: targets 2
# PLAY: random clicks 30
# PLAY-NOT: FAIL
