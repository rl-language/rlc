# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.remarks.py 2>&1 | FileCheck %s --check-prefix=QUIET --allow-empty

# the interface of a small game, with one type drawn by a custom generator
# and the others by the defaults of ui.pygame
import ui.pygame
import action

cls Board:
    BInt<0, 3>[4] slots
    Bool turn

gen py(BInt<0, 3> slot):
    """
    @cell(["", "X", "O"], [no_color(), rgb(230, 120, 120), rgb(120, 150, 230)])@
    """

gen py(Board board):
    """
    @column([label("f'player {int(v.turn) + 1}'"), field("slots", grid(board.slots, 2))])@
    """

@classes
act play() -> Game:
    frm board : Board
    frm score = 0
    frm name = "game"s
    act mark(Int x) {x >= 0, x < 4}
    board.slots[x] = 1
    score = score + 1

# CHECK: from rlc.pygame_ui import *
# CHECK: def build():
# CHECK-NEXT: return (
# CHECK-NEXT: Fields({
# CHECK-NEXT: "board": Column(
# CHECK-NEXT: Label(lambda v: f'player {int(v.turn) + 1}'),
# CHECK-NEXT: Fields({"slots": Grid(2, 4, lambda: Cell(
# CHECK-NEXT: text=lambda v: ["", "X", "O"][v.value],
# CHECK-NEXT: color=lambda v: [None, (230, 120, 120), (120, 150, 230)][v.value],
# CHECK-NEXT: ))}),
# CHECK-NEXT: ),
# CHECK-NEXT: "score": Label(),
# CHECK-NEXT: "name": Label(),
# CHECK-NEXT: })
# CHECK-NEXT: )
# CHECK-NOT: resume_index

# QUIET-NOT: remark
