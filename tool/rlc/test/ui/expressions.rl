# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: python %S/expressions_test.py %pyscript %s %stdlib
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

import ui.scene
import action

cls Unit:
    Int id

@classes
act play() -> Game:
    frm units : Unit[2]
    frm score = 0
    units[1].id = 7
    act pick(Int id, Int column, Int angle)
    score = id + column + angle

using I = Index<"unit">
using Pick = Button<"Pick">

map to_scene:
    Game -> Field<"units", Grid<2, I, Pick>>

map events:
    Pick -> OnClick<GamePick, Get<I, "id">, Add<I, Constant<1>>, Constant<90>>

# CHECK: Click(1, "GamePick", (Binding((ReadField(0, "id"),)), Binding((i0, 1,)), 90, )
