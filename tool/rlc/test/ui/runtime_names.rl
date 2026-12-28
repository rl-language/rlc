# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.mjs
# UNSUPPORTED: interpret

# Widgets whose class would be named as one of the runtimes, which a module of
# JavaScript cannot declare again: the row of the field legal, and a caption of
# elements whose collection has no name of its own.

# CHECK: class LegalRow2(Row):
# CODE: import {
# CODE-NEXT: Node, Label, {{.*}}LegalRow, {{.*}}Spots, Spot,
# CODE: class LegalRow2 extends Row {
# CODE-NOT: class Caption extends

import ui.scene
import action

cls Pair:
    Int first
    Int second

cls Three:
    Pair[3] all

@classes
act play() -> Game:
    frm legal : Pair
    act stop()

fun three(Game game) -> Three:
    let three : Three
    return three

map to_scene:
    Game -> Column<Field<Game.legal, Row<Field<Pair.first>, Field<Pair.second>>>, Computed<three, Field<Three.all, Grid<3, Boxed<Area{width: 20}, Caption<"a">>>>>>
