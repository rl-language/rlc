# How an interface is generated

RLC reads the rules of your interface and writes a Python program that draws the
game. You don't need this page to make an interface: the
[guide](game-interfaces.md) is enough.

![Your interface file becomes ui.py, your game becomes lib.so, and the window uses both](imgs/ui_overview.svg)

To see what is in `ui.py`, let's first write it by hand.

## By hand

This draws tic-tac-toe and handles the clicks:

```python
clickable = []

def draw_board(board):
    draw_text("Player " + str(board.current_player()))
    for row in range(3):
        for column in range(3):
            draw_square(board.slots[row][column], row, column)

def draw_square(slot, row, column):
    text, color = [("", "gray"), ("X", "red"), ("O", "orange")][slot]
    square = Rect(column * 70, 30 + row * 70, 64, 64)
    fill(square, color)
    write(text, square)
    clickable.append((square, row, column))

def click(mouse):
    for square, row, column in clickable:
        if square.contains(mouse):
            move = GameMark(x=column, y=row)
            if game.can_apply(move):
                game.apply(move)

while True:
    clickable.clear()
    draw_board(game.board)
    if mouse_pressed():
        click(mouse_position())
```

`draw_text`, `fill` and `write` stand for calls to pygame.

**RLC writes this same program for you.** Each of your rules gives one piece of it:

| Your rule | The piece |
| --- | --- |
| `Game -> Field<Game.board>` | `draw_board(game.board)` |
| `Game.board -> Column<Turn, Field<Board.slots>>` | `draw_board`: first the text, then the slots |
| `Turn`, a `Label` | `draw_text("Player " + ...)` |
| `Game.board.slots -> Grid2D` | the two `for` loops |
| `Game.board.slots[Int][Int] -> Mark` | `draw_square`, with its texts and colors |
| `for<X, Y> Game.board.slots[Y][X] -> OnClick<GameMark, X, Y>` | `move = GameMark(x=column, y=row)` |

## By RLC

RLC writes classes instead of functions. This is `draw_square` in `ui.py`:

```python
class BoardSlotsSwitch(Switch):
    children = [
        ("square", Square, ""),              # drawn when the slot is 0
        ("square_1", BoardSlotsSquare, ""),  # 1: a red X
        ("square_2", BoardSlotsSquare2, ""), # 2: an orange O
    ]

    def action(self, state, button):
        row, column = self.indices
        move = state.module.GameMark()
        move.x.value = column
        move.y.value = row
        return move
```

Each of its three squares is a class too. This is the red X:

```python
class BoardSlotsSquare(Square):
    text = "X"
    color = "red"
```

They are shortened a little. The code that fills the square and writes the text is
missing because it is the same in every game. It is in the base class, `Square`. The
code that chooses the square is in `Switch`.

And this is `draw_board`:

```python
class BoardColumn(Column):
    children = [
        ("computed", BoardComputed, ""),            # give it the board
        ("slots", BoardSlotsGrid2D, "slots"), # give it board.slots
    ]
```

These are all the classes, and what each one draws:

![The window, with a colored border around what each class draws](imgs/ui_nested.svg)

| By hand | In `ui.py` |
| --- | --- |
| the last loop | `Scene` |
| `draw_board` | `BoardColumn` |
| `draw_text(...)` | `BoardComputed` and `IntLabel` |
| `for row` | `BoardSlotsGrid2D` |
| `for column` | `BoardSlotsGrid` |
| `draw_square` | `BoardSlotsSwitch` |

## Where the data is

Our program has arguments and global variables. In RLC's classes, the same data has
these names:

| By hand | In a class | What it is |
| --- | --- | --- |
| the argument `slot` or `board` | `value` | what to draw |
| the arguments `row` and `column` | `self.indices` | where it is. One number for each loop around it |
| the rectangle `square` | `self.rect` | where to draw it |
| the global `clickable` | `ctx.targets` | what can be clicked |
| the global `game` | `ctx.state` | the running game |

So `ctx` is **an object that holds what would be global variables**. Every class gets
the same one. It holds a few more things that our program doesn't need:

| In `ctx` | What it is |
| --- | --- |
| `ctx.viewer` | which player is looking, to hide secrets |
| `ctx.theme`, `ctx.font` | the colors, the sizes and the font |
| `ctx.pictures` | the image files, already loaded |
| `ctx.clock`, `ctx.animations` | for animations |
| `ctx.tooltips` | for tooltips |

`ctx.state` has the game and its functions:

| In `ctx.state` | What it is |
| --- | --- |
| `state.state` | the game, with fields such as `board` |
| `state.module` | the functions and moves of the game, such as `GameMark` |
| `state.can_apply(move)`, `state.step(move)` | check a move, and make it |
| `state.ui_selection` | what the player selected with `Select` |

## How a class draws

By hand, we wrote `column * 70` because we knew the size of a square. RLC doesn't
know it, so it draws in three steps. This is what a `Column` does:

```python
def measure(self, value, ctx):      # 1. how large am I?
    sizes = [child.measure(...) for child in children]
    return the largest width, the sum of the heights

def place(self, rect):              # 2. where does each child go?
    y = rect.y
    for child, size in children, sizes:
        child.place(at y)
        y = y + the height of size

def draw(self, surface, value, ctx): # 3. draw them
    for child in children:
        child.draw(...)
```

A `Square` is simpler. Its size is fixed, it remembers its place, and it draws itself.

## From the simulation to the UI classes

Every class has a function that draws one part of the game:

```python
def draw(self, surface, value, ctx):
```

**`value` is what to draw.** It is a piece of the game: the whole game for `Scene`, the
board for `BoardColumn`, the number in one slot for `BoardSlotsSwitch`. Each class takes a
smaller piece out of its `value` and passes it to the next class. This happens again for
every frame, so what is drawn is always the current game.

**`self` is the object that draws.** There is one for each thing in the window, so there
are nine `BoardSlotsSwitch`. They are created once, when the window opens. Each one knows
its position in `self.indices`:

| `self.indices` | Meaning |
| --- | --- |
| `()` | not inside a grid |
| `(0,)` | row 0 |
| `(0, 2)` | row 0, column 2 |

Drawing doesn't use the position. A click does: it has to know which square to mark.

**`ctx` holds the settings of the window and the list of what can be clicked.** The
name is short for context. To draw an empty square, `value = 0` is not enough. The class
also needs the size of a square, its gray color and the font. They are the same for every
square, so they are kept in one object, `ctx`, and every `draw` gets it:

```python
def draw(self, surface, value, ctx):       # of a square
    fill(self.rect, self.color or ctx.theme.cell)   # the gray of an empty square
    write(self.text, ctx.font)                      # the font of the window
```

The list is `ctx.targets`. After a square is drawn, it is added to the list:

```python
square.draw(surface, value, ctx)
ctx.targets.append(square)
```

When the player clicks, the window goes through the list to find the square under the
mouse:

```python
for square in ctx.targets:
    if square.rect.contains(mouse):
        make the move of square
```

The list is emptied before each frame. That is why it grows from one step to the next in
the image below, while the settings stay the same.

**`surface` is the window**, to paint on.

This image shows the first seven calls of `draw` in a frame:

* The simulation is on the left, and the UI classes on the right. Both are trees: a box
  is inside the one it is connected to.
* A blue arrow is the `value` that a class gets. `board` goes to two classes.
* The base class is in parentheses.

![Game, board, slots and the single slots on the left, each passed as value to the draw function of the UI class on the right](imgs/ui_simulation.svg)

Look at step 6. The slot contains `2`, so `BoardSlotsSwitch` gets `value = 2`. It uses
the number to choose what to draw:

```python
self.children[2]    # BoardSlotsSquare2: an orange square with an O
```

In step 7, `ctx.targets` contains the square of step 6, which has just been drawn.
After the last square it contains all nine.

The rest of the board repeats steps 5 to 7 with other numbers.

## The base classes

They are in `rlc.pygame_ui.base`. This is which one extends which:

```text
Node
    Label
    Square
    Layout
        Grid
        Container
            Column
            Layers
                Switch
                Root
```

| Class | What it is |
| --- | --- |
| `Node` | anything that can be drawn. It has `measure`, `place`, `draw` and `action` |
| `Label` | writes a variable of the game |
| `Square` | draws a colored square with a text |
| `Layout` | draws other widgets, its children |
| `Grid` | a `Layout` with the same child for each element of an array: a `for` loop |
| `Container` | a `Layout` with a list of different children |
| `Column` | a `Container` that puts them one under the other |
| `Layers` | a `Container` that puts them over each other |
| `Switch` | shows only one of its children, chosen by a number |
| `Root` | the whole window |

## See the tree before it is generated

`to_scene(Game)` is a type that says how the game is drawn. To see it, print it. Add
this to your interface file:

```rl
fun show() -> Int:
    static_print(to_scene(Game))
    return 0
```

Then run `show`. Nothing is generated:

```bash
rlc my_game_ui.rl --interpret=show
```

With these rules, where `Mark` and `Turn` are those of [the guide](game-interfaces.md):

```rl
map to_scene:
    BInt<0, 3> -> Mark
    BInt<0, 3>[3][3] -> Grid2D
    Board -> Column<Turn, Field<Board.slots>>
```

it prints:

```text
Fields<
    Label<Text{}>,
    Column<
        Computed<Board::current_player, Label<Text{prefix: "player "}>>,
        Field<Path<Board, "slots">>
    >,
    Label<Text{}>
>
```

`Fields` shows each field of `Game`. The first is `resume_index`, which is not drawn. The
second is `board`, and the third is `score`.

Two things are missing from this tree:

* **What is inside a field or a grid.** `Field<Board.slots>` does not say how `slots` is
  drawn.
* **Rules for one place in the game**, such as `Game.board -> ...`. The tree shows the
  rule for the type instead. `ui.py` uses the right one.

To see those, print the place itself:

```rl
fun show() -> Int:
    static_print(type to_scene(Game.board))
    static_print(type to_scene(Game.board.slots))
    static_print(type to_scene(Game.board.slots[Int][Int]))
    return 0
```

For the tic-tac-toe of this page, this prints:

| Place | Tree |
| --- | --- |
| `Game.board` | `Column<Computed<Board::current_player, Label<Text{prefix: "player "}>>, Field<Path<Board, "slots">>>` |
| `Game.board.slots` | `Grid2D` |
| `Game.board.slots[Int][Int]` | `Switch<Square<Style{}>, Square<Style{text: "X", color: red}>, Square<Style{text: "O", color: orange}>>` |

## See your own ui.py

```bash
rlc tic_tac_toe_ui.rl $STDLIB/ui/pygame_entry.rl --interpret=emit_ui -o ui.py
```

`$STDLIB` is the folder `lib/rlc/stdlib` of your installation. Use `canvas_entry.rl`
and `-o ui.mjs` to get JavaScript for the browser. The classes are the same.

## How RLC writes it

The program that writes `ui.py` is a function in Rulebook, `emit_ui`. The compiler
runs it. In short, it does this, starting from `Game`:

```python
def write_class(part):
    rule = find_rule(part)          # Game.board -> Column<Turn, Field<Board.slots>>
    for inner in rule.inner_parts:  # Turn, then Game.board.slots
        write_class(inner)
    print("class", name(part, rule), ...)
```

If there is no rule for a part, it uses a standard one for its type, such as a text for
a number.

To change it, these are the files:

| File | What it does |
| --- | --- |
| [`ui.drawable`](stdlib/ui/drawable.md) | the widgets that you can write in a rule |
| [`ui.event`](stdlib/ui/event.md), [`ui.ui_value`](stdlib/ui/ui_value.md) | the clicks, and the numbers that they pass to the game |
| [`ui.emittable`](stdlib/ui/emittable.md) | `write_class`, which is called `emit_widget` there |
| [`ui.emit_shown`](stdlib/ui/emit_shown.md), [`ui.emit_parts`](stdlib/ui/emit_parts.md), [`ui.emit_actions`](stdlib/ui/emit_actions.md), [`ui.emit_animations`](stdlib/ui/emit_animations.md) | an `emit` for each widget, which writes its class |
| [`ui.emitter`](stdlib/ui/emitter.md) | the functions that write a class or a value in Python or in JavaScript |
| [`ui.clicks`](stdlib/ui/clicks.md) | checks the clicks and writes them |
| [`ui.interface`](stdlib/ui/interface.md) | puts the classes together in a file |
| [`ui.pygame_entry`](stdlib/ui/pygame_entry.md), [`ui.canvas_entry`](stdlib/ui/canvas_entry.md) | `emit_ui` for each language |
| `python/rlc/pygame_ui/base.py`, `stdlib/ui/canvas/base.mjs` | the base classes |

To add a widget for one game, see [Your own widget](interface-details.md#your-own-widget).
A widget for every game needs three things: its class in `ui.drawable`, its `emit` in
one of the `ui.emit_` files, and its base class in Python and in JavaScript.
