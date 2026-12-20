# RUN: rlc %s -i %stdlib --interpret=emit -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: python3 %t.py | FileCheck %s --check-prefix=RENDER
# RUN: rlc %s --format -i %stdlib > %t.rl
# RUN: rlc %t.rl --format -i %stdlib -i %S | diff %t.rl -

# Generates the python code that renders the tic tac toe game of
# tic_tac_toe.rl, in two stages. The first maps the types of the game onto a
# tree of user interface elements, choosing an element for each type by
# overload resolution. The second writes each element as a python class that
# can print the game as text or draw it with tkinter.

import tic_tac_toe
import string
import collections.vector

# ---------- stage 1: game types -> user interface tree ----------

# a clickable square that shows one symbol for each value
cls Cell:
    Vector<String> symbols

# the same element repeated in rows
cls<T> Grid:
    Int columns
    T cell

# a text that depends on a Bool
cls Toggle:
    String off
    String on

# a number with a title
cls Label:
    String title

cls BoardView:
    Grid<Cell> slots
    Toggle turn

cls GameView:
    BoardView board
    Label score

# by default a bounded integer shows its value
fun<Int min, Int max> ui(BInt<min, max> value) -> Cell:
    let cell : Cell
    let current = min
    while current < max:
        cell.symbols.append(to_string(current))
        current = current + 1
    return cell

fun<Int min, Int max, Int N> ui(BInt<min, max>[N] cells, Int columns) -> Grid<Cell>:
    let grid : Grid<Cell>
    grid.columns = columns
    grid.cell = ui(cells[0])
    return grid

fun ui(Bool flag) -> Toggle:
    let toggle : Toggle
    toggle.off = "false"s
    toggle.on = "true"s
    return toggle

fun ui(Int value, String title) -> Label:
    let label : Label
    label.title = title
    return label

# the choices that belong to tic tac toe
fun ui(Board board) -> BoardView:
    let view : BoardView
    view.slots = ui(board.slots, 3)
    view.slots.cell.symbols = to_vector([" "s, "X"s, "O"s])
    view.turn = ui(board.playerTurn)
    view.turn.off = "turn: X"s
    view.turn.on = "turn: O"s
    return view

fun ui(Game game) -> GameView:
    let view : GameView
    view.board = ui(game.board)
    view.score = ui(game.score, "score"s)
    return view

# ---------- stage 2: user interface tree -> python ----------

# the elements that can be written as a python class
trait<T> PythonElement:
    fun py(T element, String name) -> String

gen py(Cell cell, String name):
    """
    class @name@:
        symbols = [
            @for symbol in cell.symbols:
            @to_string(symbol)@,
            @end
        ]

        def text(self, value):
            return self.symbols[value]

        def mount(self, parent, value, on_click):
            import tkinter
            return tkinter.Button(parent, text=self.text(value), width=4, height=2, command=on_click)
    """

gen<PythonElement T> py(Grid<T> grid, String name):
    """
    class @name@:
        @py(grid.cell, "Cell"s)@

        columns = @grid.columns@
        cell = Cell()

        def rows(self, values):
            return [values[i:i + self.columns] for i in range(0, len(values), self.columns)]

        def text(self, values):
            lines = ["|".join(" " + self.cell.text(v) + " " for v in row) for row in self.rows(values)]
            return ("\n" + "+".join(["---"] * self.columns) + "\n").join(lines)

        def mount(self, parent, values, on_click):
            import tkinter
            frame = tkinter.Frame(parent)
            for i, value in enumerate(values):
                button = self.cell.mount(frame, value, lambda i=i: on_click(i))
                button.grid(row=i // self.columns, column=i % self.columns)
            return frame
    """

gen py(Toggle toggle, String name):
    """
    class @name@:
        def text(self, value):
            return @to_string(toggle.on)@ if value else @to_string(toggle.off)@

        def mount(self, parent, value):
            import tkinter
            return tkinter.Label(parent, text=self.text(value))
    """

gen py(Label label, String name):
    """
    class @name@:
        def text(self, value):
            return @to_string(label.title)@ + ": " + str(value)

        def mount(self, parent, value):
            import tkinter
            return tkinter.Label(parent, text=self.text(value))
    """

gen py(BoardView view, String name):
    """
    class @name@:
        @py(view.slots, "Slots"s)@

        @py(view.turn, "Turn"s)@

        slots = Slots()
        turn = Turn()

        def text(self, state):
            return self.slots.text(state["slots"]) + "\n" + self.turn.text(state["playerTurn"])

        def mount(self, parent, state, on_mark):
            import tkinter
            frame = tkinter.Frame(parent)
            self.slots.mount(frame, state["slots"], on_mark).pack()
            self.turn.mount(frame, state["playerTurn"]).pack()
            return frame
    """

gen py(GameView view, String name):
    """
    class @name@:
        @py(view.board, "Board"s)@

        @py(view.score, "Score"s)@

        board = Board()
        score = Score()

        def text(self, state):
            return self.board.text(state["board"]) + "\n" + self.score.text(state["score"])

        # on_mark receives the x and y arguments of the mark action
        def mount(self, parent, state, on_mark):
            import tkinter
            frame = tkinter.Frame(parent)
            columns = self.board.slots.columns
            self.board.mount(frame, state["board"], lambda i: on_mark(i % columns, i // columns)).pack()
            self.score.mount(frame, state["score"]).pack()
            return frame
    """

gen py_module(GameView view):
    """
    # generated by rlc from the tic tac toe game

    @py(view, "GameView"s)@


    if __name__ == "__main__":
        state = {"board": {"slots": [1, 2, 0, 0, 1, 0, 2, 0, 1], "playerTurn": True}, "score": 7}
        print(GameView().text(state))
    """

fun emit() -> String:
    let game : Game
    return py_module(ui(game))

# CHECK: # generated by rlc from the tic tac toe game
# CHECK: {{^}}class GameView:{{$}}
# CHECK-NEXT: {{^}}    class Board:{{$}}
# CHECK-NEXT: {{^}}        class Slots:{{$}}
# CHECK-NEXT: {{^}}            class Cell:{{$}}
# CHECK-NEXT: {{^}}                symbols = [{{$}}
# CHECK-NEXT: {{^}}                    " ",{{$}}
# CHECK-NEXT: {{^}}                    "X",{{$}}
# CHECK-NEXT: {{^}}                    "O",{{$}}
# CHECK-NEXT: {{^}}                ]{{$}}
# CHECK:      {{^}}            columns = 3{{$}}
# CHECK:      {{^}}            return ("\n" + "+".join(["---"] * self.columns) + "\n").join(lines){{$}}
# CHECK:      {{^}}        class Turn:{{$}}
# CHECK-NEXT: {{^}}            def text(self, value):{{$}}
# CHECK-NEXT: {{^}}                return "turn: O" if value else "turn: X"{{$}}
# CHECK:      {{^}}    class Score:{{$}}
# CHECK-NEXT: {{^}}        def text(self, value):{{$}}
# CHECK-NEXT: {{^}}            return "score" + ": " + str(value){{$}}
# CHECK:      {{^}}if __name__ == "__main__":{{$}}

# RENDER:      {{^}} X | O |   {{$}}
# RENDER-NEXT: {{^}}---+---+---{{$}}
# RENDER-NEXT: {{^}}   | X |   {{$}}
# RENDER-NEXT: {{^}}---+---+---{{$}}
# RENDER-NEXT: {{^}} O |   | X {{$}}
# RENDER-NEXT: {{^}}turn: O{{$}}
# RENDER-NEXT: {{^}}score: 7{{$}}
