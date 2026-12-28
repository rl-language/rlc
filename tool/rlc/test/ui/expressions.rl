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

using Pick = Button<"Pick">

map to_scene:
    Game -> Field<Game.units, Grid<2>>
    Unit -> Pick

map simulation_events:
    for<I> Game.units[I] -> OnClick<GamePick, Get<I, Unit.id>, Add<I, Constant<1>>, Constant<90>>

# The arguments are read from the game when the button is clicked, so the
# Python test sees the id it changes.
# CHECK-LABEL: class PickButton(Button):
# CHECK: id = as_number(state.state.units[self.indices[0]].id)
# CHECK-NEXT: column = self.indices[0] + 1
# CHECK-NEXT: angle = 90
# CHECK-NEXT: action = state.module.GamePick()
