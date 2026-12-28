# RUN: not rlc %s -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s

# a Field that names a field the type does not have is an error of the rule
import ui.scene
import action

cls Board:
    Int slots

map to_scene:
    Board -> Field<Board.slot>

@classes
act play() -> Game:
    frm board : Board
    act skip()

# CHECK: pygame_missing_field.rl:11:5: error: no field 'slot' on Board
