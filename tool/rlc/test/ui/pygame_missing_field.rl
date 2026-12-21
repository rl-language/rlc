# RUN: not rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s

# a Field that names a field the type does not have stops the generation
import ui.scene
import action

cls Board:
    Int slots

map to_scene:
    Board -> Field<"slot">

@classes
act play() -> Game:
    frm board : Board
    act skip()

# CHECK: error: Field names a field the shown type does not have
# CHECK: note: in widget_of(Field<"slot">, Board, Emitter<Game, Python>, String, Cursor<Path<Game, "board">, Events>)
