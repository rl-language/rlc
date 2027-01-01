# RUN: python %S/editor_buttons_test.py %pyscript %s %stdlib
# RUN: rlc %s -i %stdlib --interpret=pygame -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: python %S/classes_drive.py %pyscript %s %stdlib . --random 200 --coverage 40 | FileCheck %s --check-prefix=PLAY
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# Buttons made from actions, whose arguments come from the rules of input:
# the members of an enum, a Bool, the numbers of a BInt, the names of a
# Choice, a constant and a selection. The slots are filled by clicks whose
# argument a function of the game computes. action_buttons_canvas.rl drives
# the same interface in the browser.
import ui.scene
import action

enum Side:
    left
    right

@classes
act play() -> Game:
    frm side : Side
    frm total = 0
    frm hidden = 0
    frm slots : BInt<0, 2>[3]
    frm left = 1000
    while left != 0:
        left = left - 1
        actions:
            act turn_to(Side new_side) { new_side.value != side.value }
                side = new_side
            act answer(Bool do_it)
                if do_it:
                    total = total + 1
            act give(BInt<2, 5> amount)
                total = total + amount.value
            act heal(Int amount) { amount == 7 }
                total = total + amount
            act paint(BInt<0, 2> color)
                total = total + color.value
            act fill(BInt<0, 3> slot) { slots[slot.value] == 0 }
                slots[slot.value] = 1
            act clear(BInt<0, 3> slot) { slots[slot.value] == 1 }
                slots[slot.value] = 0

# The slots in reverse order, or a number no slot has.
fun mirrored(Game game, Int slot, Int offset) -> Int {game.left != 0}:
    return 2 - slot + offset

fun increased(Game game, Int slot) -> Int:
    return slot + 1

using Controls = Column<
    NamedFields<Game.total, Game.side>,
    ActionButtons<GameTurnTo, GameAnswer, GameGive>,
    ActionButtons<GameHeal, GamePaint, GameClear>
>

map argument:
    GameHeal.amount -> Constant<7>
    GameClear.slot -> Selected<"slot">

map value_titles:
    GamePaint.color -> Titles<["red", "deep blue"]>

map to_scene:
    Game -> Row<Controls, Field<Game.slots>>
    Game.slots[Int] -> Switch<Square<Style{}>, Square<Style{text: "X"}>>

map simulation_events:
    for<I> Game.slots[I] -> Events<OnClick<Select<"slot">, I>, OnRightClick<GameFill, Call<mirrored, Call<increased, I>, Constant<1>>>>

# CHECK-LABEL: class TotalTitled(Titled):
# CHECK-LABEL: class SideTitled(Titled):
# CHECK: ("total", TotalTitled, ""),
# CHECK-NEXT: ("side", SideTitled, ""),

# CHECK: # a button of GameTurnTo
# CHECK-NEXT: class TurnToLeftButton(Button):
# CHECK-NEXT: title = "Turn to left"
# CHECK: new_side = 0
# CHECK-NEXT: if not 0 <= new_side < 2:
# CHECK: action = state.module.GameTurnTo()
# CHECK-NEXT: action.new_side.value = new_side
# CHECK: title = "Turn to right"
# CHECK: new_side = 1
# CHECK: title = "Answer no"
# CHECK: do_it = 0
# CHECK: title = "Answer yes"
# CHECK: do_it = 1
# CHECK: title = "Give 2"
# CHECK: amount = 2
# CHECK: title = "Give 4"
# CHECK: amount = 4
# CHECK: title = "Heal"
# CHECK: amount = 7
# CHECK: title = "Paint red"
# CHECK: color = 0
# CHECK: title = "Paint deep blue"
# CHECK: color = 1
# CHECK: title = "Clear"
# CHECK: slot = selected(state, "slot")

# CHECK: slot = call(state, "mirrored", call(state, "increased", self.indices[0]), 1)
# CHECK-NEXT: if slot is None:
# CHECK-NEXT: return None

# PLAY: targets 14
# PLAY-NOT: FAIL
# PLAY: random clicks 200
# PLAY-NOT: FAIL
# PLAY: coverage 40
# PLAY-NOT: FAIL
