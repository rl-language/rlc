# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=TREE
# RUN: FileCheck %s --input-file %t.py

# the interface of a small game, with some types shown by the kinds the
# rules below give them and the others by the defaults of ui.scene
import ui.scene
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

map to_scene:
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
    static_print(to_scene(Game))
    return 0

# CHECK: from rlc.pygame_ui.base import *
# CHECK-LABEL: class BoardLabel(Label):
# CHECK-NEXT: def text(self, value):
# CHECK-NEXT: return "player " + as_text(value.player())
# CHECK-LABEL: class BoardSlotsCell(Cell):
# CHECK-NEXT: faces = [("", None), ("X", "red"), ("O", (120, 150, 230))]
# CHECK-LABEL: class BoardSlotsGrid(Grid):
# CHECK-NEXT: columns = 2
# CHECK-NEXT: count = 4
# CHECK-NEXT: item = (BoardSlotsCell, "")
# CHECK-LABEL: class BoardSlotsStyle(Styled):
# CHECK-NEXT: style = dict(cell_size=40, gap=0)
# CHECK-LABEL: class BoardRow(Row):
# CHECK-NEXT: children = [
# CHECK-NEXT: ("slots", BoardSlotsStyle, "slots"),
# CHECK-NEXT: ("turn", Label, "turn"),
# CHECK-LABEL: class BoardColumn(Column):
# CHECK-NEXT: children = [
# CHECK-NEXT: ("label", BoardLabel, ""),
# CHECK-NEXT: ("row", BoardRow, ""),
# CHECK-LABEL: class SideCell(Cell):
# CHECK-NEXT: faces = [("<", None), (">", "gray")]
# CHECK-LABEL: class LevelCell(Cell):
# CHECK-NEXT: faces = [("1", None), ("2", None)]
# CHECK-NEXT: first = 1
# CHECK-LABEL: class ScoreTitled(Titled):
# CHECK-NEXT: title = "score: "
# CHECK-NEXT: child = (Label, "score")
# CHECK-LABEL: class GameFields(Column):
# CHECK-NEXT: children = [
# CHECK-NEXT: ("board", BoardTitled, ""),
# CHECK-NEXT: ("side", SideTitled, ""),
# CHECK-NEXT: ("level", LevelTitled, ""),
# CHECK-NEXT: ("score", ScoreTitled, ""),
# CHECK-NEXT: ("name", NameTitled, ""),
# CHECK-NEXT: ]
# CHECK-NOT: resume_index
# CHECK: build = Scene
