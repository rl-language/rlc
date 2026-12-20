# Showing games with pygame

`rlc-pygame` opens a pygame window that shows the state of a game while
random legal actions are played:

```bash
rlc-pygame game.rl --move-every 15
```

The window is described by generators in `stdlib/ui/pygame.rl`. They run in
the interpreter, with `ui/pygame_entry.rl` added to the command line, and
write a Python module whose `build()` returns the widgets of
`rlc.pygame_ui`. Each frame the root widget receives the game, and every
container passes each child the part of the game it shows.

## Defaults

Without any customization:

* structs become a `Fields` column with one entry per field, without
  `resume_index`;
* arrays become a `Grid` with as many columns as elements;
* `Int`, `Float`, `Bool` and `String` become a `Label` with their text.

The defaults are chosen by the `map to_pygame` rules in `ui/pygame.rl`.

## Customizing a type

A file that imports the game can write a `py` generator for any type. It
replaces the default for that type wherever it appears. The library
generators write the Python of each widget:

```rl
import tic_tac_toe
import ui.pygame

gen py(BInt<0, 3> slot):
    """
    @cell(["", "X", "O"], [no_color(), rgb(230, 120, 120), rgb(120, 150, 230)])@
    """

gen py(Board board):
    """
    @column([label("f'player {int(v.playerTurn) + 1}'"), field("slots", grid(board.slots, 3))])@
    """
```

Then run `rlc-pygame game_ui.rl`.

| Generator | Widget |
| --- | --- |
| `label(text)` | text from a Python expression of the value `v` |
| `cell(texts, colors)` | a square whose text and color are indexed by `v.value` |
| `column(children)`, `row(children)` | children stacked vertically or horizontally, each showing the same value |
| `field(name, child)` | the child showing the field `name` of the value |
| `fields(value)` | every field with its default widget |
| `only(value, names)` | only the named fields |
| `grid(array, columns)` | the elements in rows of `columns` |
| `widget(value)` | the default, or custom, widget of a value |

`rgb(r, g, b)` and `no_color()` give the colors of `cell`. `no_color()`
uses the color of the theme.

Events are not handled yet.
