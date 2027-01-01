# RUN: python %S/editor_buttons_test.py %pyscript %s %stdlib
# RUN: rlc %s -i %stdlib --interpret=pygame -o %t.py
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/classes_drive.py %pyscript %s %stdlib %S --random 80 --coverage 60 | FileCheck %s
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# What the buttons of actions show instead of a title, pictures named after
# a value, and spots for the values that a selection does not give.
# button_content_canvas.rl runs the same interface in a browser.

import action
import bounded_arg
import ui.scene

using Slot = BInt<0, 3>

enum Suit:
    coins
    cups

    fun equal(Suit other) -> Bool:
        return self.value == other.value

@classes
act play() -> Game:
    frm last : Suit
    frm slots : Slot[3]
    frm loud = false
    frm turns = 0
    while turns < 200:
        actions:
            act draw(Suit suit) { !(suit == last) }
                last = suit
            act shout(Bool value) { value != loud }
                loud = value
            act rest()
            act swap(Slot source, Slot target) { source.value != target.value }
                slots[source.value] = target
        turns = turns + 1

fun slot_x(Game game, Int source, Int target) -> Int:
    return 32 + 70 * target

fun slot_y(Game game, Int source, Int target) -> Int:
    return 52

fun half(Game game) -> Int { game.turns % 2 == 0 }:
    return game.turns / 2

map button_content:
    GameDraw -> Field<GameDraw.suit, PictureOf<"cards/{}.png", 40, 60>>
    GameShout -> Row<Caption<"voice">, Field<GameShout.value>>
    GameRest -> Caption<"Sit down">

map argument:
    GameSwap.source -> Selected<"slot">

map simulation_events:
    for<I> Game.slots[I] -> OnClick<Select<"slot">, I>

# CODE: class LastPictureOf(PictureOf):
# CODE-NEXT: file = "cards/{}.png"
# CODE-NEXT: size = (40, 60)
# CODE-NEXT: names = ["coins", "cups"]
# CODE: source = selected(state, "slot")
# CODE: class SwapActionSpots(Spots):
# CODE-NEXT: makes = "GameSwap"
# CODE-NEXT: values = [range(0, 3)]
# CODE: class DrawCupsButton(ContentButton):
# CODE-NEXT: children = [("content", LastPictureOf, "suit")]
# CODE: action.suit.value = 1
# CODE-NEXT: return action
# CODE: class ShoutNoButton(ContentButton):
# CODE: action.value = 0 != 0

# CHECK-NOT: FAIL
# CHECK: random clicks 80
# CHECK-NOT: FAIL
# CHECK: coverage 60
map to_scene:
    Game -> Column<
        Field<Game.last, PictureOf<"cards/{}.png", 40, 60>>,
        Layers<
            Field<Game.slots, Grid<3, Switch<
                Square<Style{text: "a"}>,
                Square<Style{text: "b"}>,
                Square<Style{text: "c"}>
            >>>,
            ActionSpots<GameSwap, slot_x, slot_y, Ring<Circle{radius: 9, width: 3}>>
        >,
        Computed<half, Label<Text{prefix: "half "}>>,
        LegalButtons<GameDraw, GameShout>,
        ActionButtons<GameRest>
    >
