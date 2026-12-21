# RUN: rlc %S/ui.rl %stdlib/ui/pygame_classes_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.py 2>/dev/null
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/../../ui/classes_drive.py %pyscript %S/ui.rl %stdlib %S --random 200 2>/dev/null | FileCheck %s
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# The interface of ui.rl as Python classes for pygame, played with clicks:
# placing blips on the map, moving and assaulting with the units, and the
# buttons.

# CODE: # Game.board.map[i0][i1]: Cell
# CODE-NEXT: class BoardMapCell(Cell):
# CODE: buttons = (1,)
# CODE-EMPTY:
# CODE-NEXT:     def action(self, state, button):
# CODE-NEXT:         if button == 1:
# CODE-NEXT:             return callback(state, "place_at", self.indices[1], self.indices[0])
# CODE: # Game.board.units[i0].kind: Cell
# CODE-NEXT: class BoardUnitsKindCell(Cell):
# CODE: buttons = (1, 3)
# CODE: action = state.module.GameBeginMove()
# CODE-NEXT: action.unit_id.value = unit_id
# CODE: if button == 3:
# CODE: action = state.module.GameAssault()
# CODE: class BoardUnitsScatter(Scatter):
# CODE-NEXT:     x, y = "x", "y"
# CODE-NEXT:     item = (BoardUnitsKindCell, "kind")
# CODE: class BoardStyle(Styled):
# CODE-NEXT:     style = dict(cell_size=22, font_size=20, gap=1)
# CODE: class TurnTitled(Titled):
# CODE-NEXT:     title = "turn "
# CODE-NEXT:     child = (IntLabel, "turn_count.value")
# CODE: class EndMoveButton(Button):
# CODE-NEXT:     title = "End move"
# CODE: class Scene(Root):
# CODE-NEXT:     child = (BoardRow, "board")

# CHECK: targets 820
# CHECK-NEXT:   BoardMapCell 812
# CHECK-NEXT:   BoardUnitsKindCell 5
# CHECK-NEXT:   DoNothingButton 1
# CHECK-NEXT:   EndMoveButton 1
# CHECK-NEXT:   PassTurnButton 1
# CHECK-NEXT: legal 6
# CHECK-NEXT: random clicks 200
# CHECK-NEXT: refused
