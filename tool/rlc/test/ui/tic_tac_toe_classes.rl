# RUN: rlc %S/tic_tac_toe_ui.rl %stdlib/ui/pygame_entry.rl -i %stdlib -i %S/.. --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: python %S/click_test.py %pyscript %S/tic_tac_toe_ui.rl %stdlib %S/..
# RUN: python %S/classes_drive.py %pyscript %S/tic_tac_toe_ui.rl %stdlib %S/.. --random 9 2>/dev/null | FileCheck %s --check-prefix=DRIVE
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# The interface of tic_tac_toe_ui.rl as Python classes for pygame, drawn
# and clicked by click_test.py.

# CHECK: from rlc.pygame_ui.base import *
# CHECK: # Int: Label
# CHECK-NEXT: class IntLabel(Label):
# CHECK-NEXT:     def text(self, value):
# CHECK-NEXT:         return "player " + as_text(value) + ""
# CHECK: function = ["current_player", "can_current_player"]
# CHECK: # Game.board.slots[i0][i1]: Square
# CHECK-NEXT: class BoardSlotsSquare(Square):
# CHECK-NEXT:     text = "X"
# CHECK-NEXT:     color = "red"
# CHECK: # Game.board.slots[i0][i1]: Switch
# CHECK-NEXT: class BoardSlotsSwitch(Switch):
# CHECK-NEXT:     children = [
# CHECK-NEXT:         ("square", Square, ""),
# CHECK-NEXT:         ("square_1", BoardSlotsSquare, ""),
# CHECK-NEXT:         ("square_2", BoardSlotsSquare2, ""),
# CHECK-NEXT:     ]
# CHECK-EMPTY:
# CHECK-NEXT:     buttons = (1,)
# CHECK-EMPTY:
# CHECK-NEXT:     def action(self, state, button):
# CHECK-NEXT:         if button == 1:
# CHECK-NEXT:             x = self.indices[1]
# CHECK-NEXT:             if not 0 <= x < 3:
# CHECK-NEXT:                 return None
# CHECK-NEXT:             y = self.indices[0]
# CHECK-NEXT:             if not 0 <= y < 3:
# CHECK-NEXT:                 return None
# CHECK-NEXT:             action = state.module.GameMark()
# CHECK-NEXT:             action.x.value = x
# CHECK-NEXT:             action.y.value = y
# CHECK-NEXT:             return action
# CHECK-NEXT:         return None
# CHECK: class BoardSlotsGrid2D(Grid):
# CHECK-NEXT:     columns = 1
# CHECK-NEXT:     count = 3
# CHECK-NEXT:     item = (BoardSlotsGrid, "")
# CHECK: class BoardColumn(Column):
# CHECK-NEXT:     children = [
# CHECK-NEXT:         ("computed", BoardComputed, ""),
# CHECK-NEXT:         ("slots", BoardSlotsGrid2D, "slots"),
# CHECK-NEXT:     ]
# CHECK: child = (Label, "score")
# CHECK: class Scene(Root):
# CHECK-NEXT:     child = (GameFields, "")
# CHECK: build = Scene

# DRIVE: targets 9
# DRIVE-NEXT:   BoardSlotsSwitch 9
# DRIVE-NEXT: legal 9
# DRIVE-NEXT: random clicks
# DRIVE-NEXT: refused BoardSlotsSwitch 1
