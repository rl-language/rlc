# RUN: rlc %S/ui.rl -i %stdlib -i %S --interpret=pygame -o %t.py 2>/dev/null
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/../../ui/classes_drive.py %pyscript %S/ui.rl %stdlib %S --random 200 --actions --coverage 150 2>/dev/null | FileCheck %s
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# The interface of ui.rl as Python classes for pygame, where every
# action has a click: a click on a unit selects it, the orders act on the
# selected unit, and buttons made from the actions turn, move and roll.
# The driver plays with the list of legal actions shown, then checks along
# a random game that each legal action has a click that does it.

# CODE: # Game.board.map[i0][i1]: Switch
# CODE-NEXT: class BoardMapSwitch(Switch):
# CODE: buttons = (1,)
# CODE-EMPTY:
# CODE-NEXT:     def action(self, state, button):
# CODE-NEXT:         if button == 1:
# CODE-NEXT:             index = call(state, "spawn_index", self.indices[1], self.indices[0])
# CODE-NEXT:             if index is None:
# CODE-NEXT:                 return None
# CODE-NEXT:             if not 0 <= index < 6:
# CODE-NEXT:                 return None
# CODE-NEXT:             action = state.module.GamePlaceBlip()

# A unit selects on a left click, and shoots with the selected unit on a
# right click, which is not legal while nothing is selected.
# CODE-LABEL: class BoardUnitsKindSwitch(Switch):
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
# CODE-NEXT:     x = "x"
# CODE-NEXT:     y = "y"
# CODE-NEXT:     item = (BoardUnitsKindSwitch, "kind")
# CODE: class BoardWithSizes(WithSizes):
# CODE-NEXT:     style = dict(square_size=22, font_size=20, gap=1)
# CODE: class BoardTurnCountTitled(Titled):
# CODE-NEXT:     title = "turn_count: "
# CODE-NEXT:     child = (Label, "turn_count.value")

# CODE-LABEL: class BeginMoveButton(Button):
# CODE: unit_id = selected(state, "unit")
# CODE: action = state.module.GameBeginMove()

# Each button gives its direction after the selected unit.
# CODE-LABEL: class TurnLeftButton(Button):
# CODE: id = selected(state, "unit")
# CODE: direction = 0
# CODE: action = state.module.GameTurn()
# CODE-LABEL: class TurnUpButton(Button):
# CODE: direction = 2
# CODE-LABEL: class BoardActionButtons3(Row):
# CODE-NEXT: children = [
# CODE-NEXT: ("turn_left", TurnLeftButton, ""),
# CODE-NEXT: ("turn_right", TurnRightButton, ""),

# CODE-LABEL: class MoveUpButton(Button):
# CODE-NOT: selected
# CODE: action = state.module.GameMove()

# CODE-LABEL: class RollDice6Button(Button):
# CODE: roll1 = 6
# CODE: action = state.module.GameRollDice()

# CODE-LABEL: class GuardRerollNoButton(Button):
# CODE: do_it = 0
# CODE: action = state.module.GameGuardReroll()
# CODE-NEXT: action.do_it = do_it != 0

# CHECK: targets
# CHECK: ActionItem 6
# CHECK: BoardUnitsKindSwitch 10
# CHECK: QuitButton 1
# CHECK: RollDice6Button 1
# CHECK: TurnUpButton 1
# CHECK-NOT: FAIL
# CHECK: random clicks 200
# CHECK-NOT: FAIL
# CHECK: refused
# CHECK-NOT: FAIL
# CHECK: coverage 150
# CHECK-NOT: FAIL
