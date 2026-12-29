# RUN: rlc %s -i %stdlib --interpret=show | FileCheck %s --check-prefix=SEVERAL
# RUN: rlc %s -i %stdlib --interpret=show --action=lone | FileCheck %s --check-prefix=LONE
# RUN: rlc %s -i %stdlib --interpret=pygame -o %t.py
# RUN: FileCheck %s --input-file %t.py --check-prefix=PYTHON
# RUN: rlc %s -i %stdlib --interpret=canvas -o %t.mjs
# RUN: FileCheck %s --input-file %t.mjs --check-prefix=CANVAS

# `Unnamed` shows the fields of a class without their names. A class with a
# single field is shown so without a rule, and the field of a game that says
# where its action waits does not count.

import ui.scene
import action

cls Score:
    Int points

cls Board:
    BInt<0, 3>[4] slots
    Bool turn

cls Pair:
    Int first
    Score second

using Mark = Switch<Square<Style{}>, Square<Style{text: "X"}>, Square<Style{text: "O"}>>

map to_scene:
    BInt<0, 3>[4] -> Grid<2>
    BInt<0, 3> -> Mark
    Board -> Unnamed
    Pair -> Unnamed

map simulation_events:
    for<I> Game.board.slots[I] -> OnClick<GameMark, I>
    for<I> Lone.board.slots[I] -> OnClick<LonePush, I>

@classes
act play() -> Game:
    frm board : Board
    frm score : Score
    frm pair : Pair
    while true:
        act mark(BInt<0, 4> x) {board.slots[x.value].value == 0}
        board.slots[x.value] = 1
        score.points = score.points + 7

@classes
act lone() -> Lone:
    frm board : Board
    while true:
        act push(BInt<0, 4> x)
        board.slots[x.value] = 1

# SEVERAL: Game: Fields
# SEVERAL-NEXT: board: Titled "board: " {{.*}} > Unnamed
# SEVERAL-NEXT: slots: Grid<2>
# SEVERAL-NEXT: [0]: Switch > Square {{.*}}GameMark {x: 0}
# SEVERAL: turn: Label "false"
# SEVERAL-NEXT: score.points: Titled "score: " {{.*}} > Label "0"
# SEVERAL-NEXT: pair: Titled "pair: " {{.*}} > Unnamed
# SEVERAL-NEXT: first: Label "0"
# SEVERAL-NEXT: second.points: Label "0"

# LONE: Lone.board: Unnamed
# LONE-NEXT: slots: Grid<2>
# LONE-NEXT: [0]: Switch > Square {{.*}}LonePush {x: 0}
# LONE: turn: Label "false"

# PYTHON: class BoardUnnamed(Column):
# PYTHON-NEXT: children = [
# PYTHON-NEXT: ("slots", BoardSlotsGrid, "slots"),
# PYTHON-NEXT: ("turn", Label, "turn"),
# PYTHON: title = "score: "
# PYTHON-NEXT: child = (Label, "score.points")
# PYTHON: class PairUnnamed(Column):
# PYTHON-NEXT: children = [
# PYTHON-NEXT: ("first", Label, "first"),
# PYTHON-NEXT: ("second", Label, "second.points"),

# CANVAS: class BoardUnnamed extends Column {
# CANVAS: class PairUnnamed extends Column {
