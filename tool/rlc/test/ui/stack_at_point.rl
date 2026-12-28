# RUN: rlc %s -i %stdlib --interpret=pygame -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: rlc %s -i %stdlib --interpret=canvas -o %t.mjs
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
    Game.tokens -> Stacked<Placed<center, center, Label<Text{}>>>
    Game -> Field<Game.tokens>
