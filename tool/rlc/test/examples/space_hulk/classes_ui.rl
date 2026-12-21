# RUN: rlc %S/ui.rl %stdlib/ui/pygame_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.py 2>/dev/null
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/../../ui/classes_drive.py %pyscript %S/ui.rl %stdlib %S --random 200 --actions --coverage 150 2>/dev/null | FileCheck %s
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# The interface of ui.rl as Python classes for pygame, where every
# action has a click: a click on a unit selects it, the orders act on the
# selected unit, and the pads of direction_pad.rl turn, step and roll.
# The driver plays with the list of legal actions shown, then checks along
# a random game that each legal action has a click that does it.

# CODE: # Game.board.map[i0][i1]: Cell
# CODE-NEXT: class BoardMapCell(Cell):
# CODE: buttons = (1,)
# CODE-EMPTY:
# CODE-NEXT:     def action(self, state, button):
# CODE-NEXT:         if button == 1:
# CODE-NEXT:             return callback(state, "place_at", self.indices[1], self.indices[0])

# A unit selects on a left click, and shoots with the selected unit on a
# right click, which is not legal while nothing is selected.
# CODE-LABEL: class BoardUnitsKindCell(Cell):
# CODE: buttons = (1, 3)
# CODE: if button == 1:
# CODE-NEXT: return select(state, "unit", self.indices[0])
# CODE-NEXT: if button == 3:
# CODE-NEXT: unit_id2 = selected(state, "unit")
# CODE-NEXT: if unit_id2 is None:
# CODE-NEXT: return None
# CODE: target_id = self.indices[0]
# CODE: action = state.module.GameShoot()
# CODE: def is_selected(self, state):
# CODE-NEXT: return selected(state, "unit") == self.indices[0]

# CODE: class BoardUnitsScatter(Scatter):
# CODE-NEXT:     x, y = "x", "y"
# CODE-NEXT:     item = (BoardUnitsKindCell, "kind")
# CODE: class BoardStyle(Styled):
# CODE-NEXT:     style = dict(cell_size=22, font_size=20, gap=1)
# CODE: class TurnTitled(Titled):
# CODE-NEXT:     title = "turn "
# CODE-NEXT:     child = (Label, "turn_count.value")

# CODE-LABEL: class MoveButton(Button):
# CODE: unit_id = selected(state, "unit")
# CODE: action = state.module.GameBeginMove()

# A direction pad: each button adds its direction after the selected unit.
# CODE-LABEL: class TurnUpButton(Button):
# CODE: id = selected(state, "unit")
# CODE: absolute_direction = 2
# CODE: action = state.module.GameTurn()
# CODE-LABEL: class TurnLeftButton(Button):
# CODE: absolute_direction = 0
# CODE-LABEL: class TurnUpDown(Column):
# CODE-NEXT: children = [
# CODE-NEXT: ("turn_up", TurnUpButton, ""),
# CODE-NEXT: ("turn_down", TurnDownButton, ""),
# CODE-LABEL: class TurnDirectionPad(Row):
# CODE-NEXT: children = [
# CODE-NEXT: ("turn_left", TurnLeftButton, ""),
# CODE-NEXT: ("turn_up_down", TurnUpDown, ""),
# CODE-NEXT: ("turn_right", TurnRightButton, ""),

# CODE-LABEL: class StepUpButton(Button):
# CODE-NOT: selected
# CODE: action = state.module.GameMove()

# CODE-LABEL: class Roll6Button(Button):
# CODE: roll1 = 6
# CODE: action = state.module.GameRollDice()

# A Bool argument is set from a constant.
# CODE-LABEL: class KeepRollButton(Button):
# CODE: do_it = 0
# CODE: action = state.module.GameGuardReroll()
# CODE-NEXT: action.do_it = do_it != 0

# CHECK: targets
# CHECK: ActionItem 6
# CHECK: BoardUnitsKindCell 5
# CHECK: QuitButton 1
# CHECK: Roll6Button 1
# CHECK: TurnUpButton 1
# CHECK-NOT: FAIL
# CHECK: random clicks 200
# CHECK-NOT: FAIL
# CHECK: refused
# CHECK-NOT: FAIL
# CHECK: coverage 150
# CHECK-NOT: FAIL
