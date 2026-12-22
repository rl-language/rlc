# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --check-prefix=JS --input-file %t.mjs
# UNSUPPORTED: interpret

# CHECK: stack = True
# JS: static stack = true;
import ui.scene

@classes
act play() -> Game:
    frm tokens : Int[2]
    act finish()

fun center(Game g, Int index) -> Int:
    return 32

map to_scene:
    Game.tokens -> Placed<center, center, StackAtPoint, Label<Text{}>>
    Game -> Field<"tokens">
