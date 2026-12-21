# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=TREE
# RUN: FileCheck %s --input-file %t.py

# the interface of a small game, with some types shown by the kinds the
# rules below give them and the others by the defaults of ui.pygame
import ui.pygame
import action

cls Board:
    BInt<0, 3>[4] slots
    Bool turn
    fun player() -> Int:
        return int(self.turn) + 1

enum Side:
    left
    right

using Slot = Cell<[
    Face{},
    Face{text: "X", color: red},
    Face{text: "O", color: Rgb{120, 150, 230}}
]>

map to_pygame:
    BInt<0, 3> -> Slot
    BInt<0, 3>[4] -> Style<Sizes{cell: 40, gap: 0}, Grid<2>>
    Board -> Column<Label<Text{prefix: "player ", method: "player"}>, Row<Field<"slots">, Field<"turn">>>
    Side -> Cell<[Face{text: "<"}, Face{text: ">", color: gray}]>
    BInt<1, 3> -> Cell<[Face{text: "1"}, Face{text: "2"}]>

@classes
act play() -> Game:
    frm board : Board
    frm side : Side
    frm level : BInt<1, 3>
    frm score = 0
    frm name = "game"s
    act mark(Int x) {x >= 0, x < 4}
    board.slots[x] = 1
    score = score + 1

fun show() -> Int:
    # TREE: remark: Fields<
    # TREE-NEXT: {{^}}    Label<Text{}>,
    # TREE-NEXT: {{^}}    Column<
    # TREE-NEXT: {{^}}        Label<Text{prefix: "player ", method: "player"}>,
    # TREE-NEXT: {{^}}        Row<Field<"slots">, Field<"turn">>
    # TREE-NEXT: {{^}}    >,
    # TREE-NEXT: {{^}}    Cell<2, [Face{text: "<"}, Face{text: ">", color: gray}]>,
    # TREE-NEXT: {{^}}    Cell<2, [Face{text: "1"}, Face{text: "2"}]>,
    # TREE-NEXT: {{^}}    Label<Text{}>,
    # TREE-NEXT: {{^}}    Label<Text{}>
    # TREE-NEXT: {{^}}>
    static_print(to_pygame(Game))
    return 0

# CHECK: from rlc.pygame_ui import *
# CHECK: def build():
# CHECK-NEXT: return (
# CHECK-NEXT: Fields({
# CHECK-NEXT: "board": Column(
# CHECK-NEXT: Label(text("player ", "player", "")),
# CHECK-NEXT: Row(
# CHECK-NEXT: Fields({
# CHECK-NEXT: "slots": Style(Grid(2, 4, lambda: Cell.of([("", None), ("X", "red"), ("O", (120, 150, 230))])), cell=40, font=None, gap=0),
# CHECK-NEXT: }),
# CHECK-NEXT: Fields({
# CHECK-NEXT: "turn": Label(),
# CHECK-NEXT: }),
# CHECK-NEXT: ),
# CHECK-NEXT: ),
# CHECK-NEXT: "side": Cell.of([("<", None), (">", "gray")]),
# CHECK-NEXT: "level": Cell.of([("1", None), ("2", None)], 1),
# CHECK-NEXT: "score": Label(),
# CHECK-NEXT: "name": Label(),
# CHECK-NEXT: })
# CHECK-NEXT: )
# CHECK-NOT: resume_index
