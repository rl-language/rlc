# Showing games with pygame

`rlc-pygame` opens a game window. Interactive scenes wait for clicks.
Scenes without handlers play a random legal action every 15 frames.
To enable autoplay explicitly, run

```bash
rlc-pygame game.rl --move-every 15
```

pygame is not installed with the rlc packages: install it with
`pip install pygame` before running `rlc-pygame`.

`--screenshot shot.png` saves the last frame, which together with
`--frames` is handy without a display (`SDL_VIDEODRIVER=dummy`).

The window is described by types. `stdlib/ui/scene.rl` describes a scene
independently of the library that draws it: the `map to_scene` rules give
each type of the game a kind, such as a label, a grid or a column. The
pygame backend, `stdlib/ui/pygame.rl`, turns each kind into a widget of
`rlc.pygame_ui`: the interpreter, with `ui/pygame_entry.rl` added to the
command line, writes a Python module whose `build()` returns them. Each
frame the root widget receives the game, and every container passes each
child the part of the game it shows.

A file describing the interface of a game imports only `ui.scene`;
`rlc-pygame` adds the backend.

## Defaults

Without any customization:

* structs become `Fields`, with one entry per field after its name,
  without `resume_index`;
* enums become an `EnumLabel`, the name of their member;
* arrays become a `Grid` with as many columns as elements;
* `Vector` and `BoundedVector` become a `List`;
* `BInt`, `Hidden` and `HiddenInformation` show their `value` field;
* `Int`, `Float`, `Bool` and `String` become a `Label` with their text.

Other containers, such as a class of the game that wraps a vector, are
mapped by the game onto one of these, as in
`for<T, Int N> CheckedVector<T, N> -> Field<"_data">`.

## Customizing

A file that imports the game adds rules for the types it wants to show
differently. The most specific rule wins, so these replace the defaults:

```rl
import tic_tac_toe
import ui.scene

using X = Index<"x">
using Y = Index<"y">
using Mark = Cell<[Face{}, Face{text: "X", color: red}, Face{text: "O", color: blue}]>
using Turn = Label<Text{prefix: "player ", method: "current_player"}>

map to_scene:
    BInt<0, 3> -> Mark
    BInt<0, 3>[9] -> Grid<3, X, Y>
    Board -> Column<Turn, Field<"slots">>

map events:
    Mark -> OnClick<GameMark, X, Y>
```

Then run `rlc-pygame game_ui.rl`. The kinds are configured by their
template arguments, which are values written as literals (see
[value template arguments](value_template_arguments.md)), so the whole
interface is a type that can be printed:

```rl
fun show() -> Int:
    static_print(to_scene(Game))
    static_print(type to_scene(BInt<0, 3>))
    return 0
```

A type that does not fit in 80 columns is printed as a tree, one argument
per line:

```text
Fields<
    Label<Text{}>,
    Column<
        Label<Text{prefix: "player ", method: "current_player"}>,
        Field<"slots">
    >,
    Label<Text{}>
>
Cell<
    3,
    [
        Face{},
        Face{text: "X", color: red},
        Face{text: "O", color: blue}
    ]
>
```

`Field<"slots">` names the field and not its kind, so the kind of a field
is printed by its own `static_print`. The `type` form is needed when the
argument contains a type with `<`, which an expression cannot hold.

The first entry is the hidden `resume_index` of the action frame.

| Kind | Widget |
| --- | --- |
| `Label<Text{prefix, method, suffix}>` | the value, or what its method `method` returns, between `prefix` and `suffix` |
| `EnumLabel` | the name of the member of an enum |
| `Cell<faces>` | a square showing one face for each value of a bounded integer or an enum, the first face for its smallest value |
| `Grid<columns>`, `Grid<columns, kind>` | the elements of an array in rows of `columns`, with the kind of their type or with `kind` |
| `Layers<kinds...>` | children drawn over each other from the top left corner, the first at the bottom |
| `Scatter<"x", "y">`, `Scatter<"x", "y", kind>` | the elements of a vector or an array, each on the square of a grid at the column and row its fields `x` and `y` hold; drawn in `Layers` over a `Grid` |
| `Titled<"text", kind>` | a fixed text before the child |
| `Style<Sizes{cell, font, gap}, kind>` | the child with other sizes in pixels; the sizes left out, or given as `theme`, keep those of the theme |
| `Column<kinds...>`, `Row<kinds...>` | children stacked vertically or horizontally, each showing the whole value |
| `Field<"name">`, `Field<"name", kind>` | the field `name` of the value, shown with the kind of its type or with `kind` |
| `Fields<kinds...>` | every field after its name, each with the kind of its type |
| `List<>`, `List<kind>` | the elements of a vector or an array, stacked vertically |

A `Face{text, color}` gives the text of a cell and its color: a `Palette`
member such as `red` or `blue`, `Rgb{r, g, b}`, or `none` for the color of
the theme. Omitted fields keep their default, so `Face{}` is an empty cell
in the color of the theme.

`Cell` is declared as `cls<Int Count, Face[Count] Faces> Cell`, and `Count`
is deduced from the faces given, so it prints as `Cell<3, [...]>`.

## Click handlers

Try the example with
`rlc-pygame tool/rlc/test/ui/tic_tac_toe_ui.rl -i tool/rlc/test`.
The first map chooses the widget. The second matches the resulting widget
type. Aliases for the same type share handlers. Use distinct widget types
or attach a handler to one occurrence with `WithEvents`.

* `Grid<3, X, Y>` supplies zero-based column and row. With one index it
  supplies the flat element number. Without indices it binds nothing.
* `List<I>` and `Scatter<"x", "y", I>` supply the element number.
  The two strings tell Scatter where to draw each piece.
* An explicit child kind follows the indices, as in `Grid<3, X, Y, Mark>`.
  Descendants can use bindings from enclosing containers.
* `OnClick<GameMark, X, Y>` passes the column first and the row second.
  Argument names in the game do not matter. Use `Events<OnClick<...>,
  OnRightClick<...>>` for both buttons or `Button<"Pass">` for a text button.

The compiler resolves generated action types after checking actions.
When generating the UI, the interpreter checks the action against the game,
the number of arguments, their types (`Int` or `BInt`), and the available
indices. At click time the topmost matching widget gets the event.
Out-of-range arguments and illegal actions leave the game unchanged.

A green outline marks legal left clicks. An inset purple outline marks
legal right clicks. Hovering over an enabled target shows a blue outline
and a hand cursor on supported displays. Buttons with no legal handler
are dimmed. The UI checks legality again when you click.

The renderer evaluates callback preconditions while drawing. Keep them
free of side effects and include any conditions that should disable the
target. A callback without a precondition stays available until the game
ends. The renderer cannot infer legality from checks inside its body.
When drawing directly from Python, pass the game state wrapper as
`draw(surface, root, state.state, ctx, state)` to enable feedback.

For custom logic, define a function in the UI file and attach it directly
to a widget. This example uses the same X, Y and Mark as above, omitting
the events map and replacing the array rule.

```rl
fun click_tile(Game game, Int row, Int col) {game.score == 10}:
    game.score = 10 * row + col

using Clickable = WithEvents<Mark, OnRightClick<Callback<click_tile>, Y, X>>

map to_scene:
    BInt<0, 3>[9] -> Grid<3, X, Y, Clickable>
```

The compiler resolves the free function named in `Callback<click_tile>`.
Overloads and template functions are rejected. The generator checks the
signature and the launcher verifies the exported wrapper at startup.
It must take the game followed by one Int per index and return nothing.
Dispatch checks the function precondition. Inside the function, check
each game action with `can` before applying it.

## Events on simulation types

Use `simulation_events` when the action belongs to a game value and
should follow changes to its presentation. In the Tic-Tac-Toe example,
replace the `events` rule for Mark with this rule.

```rl
map simulation_events:
    Board -> OnClick<GameMark, X, Y>
```

The board introduces the handler. Its column contains a passive turn
label and a field showing the slots. The grid binds X and Y before the
handler reaches the cell. The generator visits the element type once,
so nine cells count as one target.

A simulation node is entered at the root, at each displayed field and
at each collection element, including children with an explicit widget
type. Layout and styling keep the same simulation value. Each branch
stops forwarding the handler at its first compatible widget. If zero
or multiple branches accept the handler, generation reports an error
at the simulation rule. Use a direct `events` rule to select one widget
in an ambiguous layout.

Cells and buttons accept both mouse buttons by default. `WithEvents`
inherits its child's behaviour. To change the defaults for a particular
widget type, add a more specific rule.

```rl
map behaviours:
    Portrait -> ClickTarget
    HealthBar -> PassiveWidget
```

Direct widget handlers and simulation handlers can coexist on the same
widget when they use different mouse buttons. Duplicate handlers for a
mouse button are an error.

## Mapping individual simulation fields

A path can select a particular field even when several fields share a type.
For example, suppose both health and ammunition are integers.

```rl
map to_scene:
    Stats.health -> Label<Text{prefix: "HP "}>
    Stats.ammo -> Label<Text{prefix: "Ammo "}>
    Game.player.stats.health -> HealthBar

map simulation_events:
    for<I> Game.board.units[I] -> OnClick<GameBeginMove, I>
    for<X, Y> Game.board.tiles[Y][X] -> OnClick<GameMark, X, Y>
```

At each simulation node the generator tries the full path first, then
successively shorter paths rooted at the enclosing types, then the
ordinary type rule. For example, `Game.player.stats.health` wins over
`Stats.health`, which wins over `Int`. An explicit child widget still
overrides scene selection. Simulation events are resolved independently.

`Game.board.units[I]` is shorthand for `Path<Game, "board", "units", I>`.
Use the explicit form for a path that starts with an index, since
`T[N]` already denotes an array type. The compiler checks field names
and follows arrays and `get(Int)` methods. Use `Int` in a subscript
when you only need to match the element.

Each captured index is the position in its simulation collection.
A flat nine-element array displayed by `Grid<3>` supplies one index
from 0 through 8. Use named grid bindings for column and row. With
nested arrays, each subscript binds a separate index and the handler
can take them in either order. Layout widgets add no steps.

A direct call like `to_scene(Stats)` has no enclosing path. Query
`to_scene(Game.player.stats.health)` to check a particular rule.

## Space Hulk

`tool/rlc/test/examples/space_hulk/ui.rl` draws the units of space hulk,
which the game keeps in a vector with their coordinates, over its map, an
array of 28 rows of 29 squares:

```rl
using MapRow = Index<"row">
using MapColumn = Index<"column">
using UnitId = Index<"unit_id">
using Map = Style<
    Sizes{cell: 22, font: 20, gap: 1},
    Layers<Field<"map">, Field<"units">>
>

map to_scene:
    Game -> Field<"board">
    Board -> Row<Map, Status>
    Board.map -> Grid<1, MapRow, Grid<29, MapColumn, Tile>>
    Board.units -> Scatter<"x", "y", UnitId>
    Unit -> Field<"kind">
    UnitKind -> Piece

map events:
    Tile -> OnClick<Callback<place_at>, MapColumn, MapRow>
    Piece -> OnRightClick<GameAssault, UnitId>

map simulation_events:
    for<I> Game.board.units[I] -> OnClick<GameBeginMove, I>
```

The left click captures the unit’s position in the vector and follows
the `kind` field to the piece. The right click attaches directly to
`Piece` and uses the named scatter index.

The kind given to the inner `Grid` keeps `Tile` to the squares of the map,
while other fields of type `BInt<0, 5>` keep their default.

![space hulk](images/space_hulk_ui.png)

## New kinds

A kind is a class of `ui.scene`, or of a program, with a generator
`emit(kind, value)` in the pygame backend that returns the Python of its
widget. Any class that has one can appear in a rule:

```rl
cls<StringLiteral Expression> PyLabel:
    Bool unused

fun<StringLiteral Expression, V> emit(PyLabel<Expression> kind, V value) -> String:
    return "Label(lambda v: "s + s(Expression) + ")"s
```

`widget(value)` returns the widget of a value with the kind its type maps
to, which kinds that contain others use for their children. A file that
declares emit functions imports `ui.pygame`.

Custom containers can take `UIScope<G> scope` and a fourth template-typed
argument `P pending`. Pass both to `emit_kind(child, value, scope, pending)`
for a layout child showing the same value. For a new simulation value,
call `widget(value, scope, pending)` or, with an explicit kind,
`simulation_widget(kind, value, scope, pending)`. The older three-argument
emitters still receive indices, but cannot forward pending handlers.

## Reporting errors in a generator

Import `diagnostics` to report an interpreter error at the rule that
provided a type. For example, inside a generator with type parameter K,
use the following when an event is invalid.

```rl
let location = source_location(events(K))
error_at(location, "invalid event")
```

The compile-time builtin `source_location` returns a StringLiteral with
the file, line and column of the selected result. Two rules returning
the same type retain separate locations. A bare type such as `Int` has
no selected return and is rejected. The interpreter accepts a String
or StringLiteral as the message and stops generation. For inline handlers
the UI generator points to the enclosing scene rule.

## Binding expressions

```rl
using I = Index<"unit">
using Pick = Button<"Pick">

map to_scene:
    Game -> Field<"units", Grid<2, I, Pick>>

map events:
    Pick -> OnClick<GamePick, Get<I, "id">, Add<I, Constant<1>>, Constant<90>>
```

For the second unit with id 7 this passes `(7, 2, 90)`. `I` is the
zero-based position. `Get<I, "id">` reads the current element at the
collection that bound I, even when the target is inside another widget.
Either coordinate of a two-index grid identifies the same element.
The field must be an Int or BInt. The renderer reads it again on each
draw, including after a reset or a change in collection order.

`Constant<N>` supplies an integer and `Add<A, B>` sums two expressions.
They can be nested and work with both actions and function callbacks.

## Checking interactions without a renderer

Import `ui.inspect` and call `resolve_scene(game)` from an interpreter
entry point. It walks the built-in scene containers in tree order and
returns a vector of interactive targets. Each target records its widget
type name, the enclosing index names and the resolved clicks. A collection
is visited once with a representative element, even for an empty vector.
Custom containers can implement `inspect_children(inspector, kind, value,
pending)` and pass the pending handlers to `inspect_kind` for layout
children or `inspect_value` for new simulation values. Other custom widgets
are leaves.

Backends that already walk the tree can use `ui.bindings` directly.
For a collection, save `scope.names.size()`, call
`bind_indices(kind, scope, limit, element)`, visit the element, then call
`unbind_indices(scope, start)`. Start with an empty `Events<>` pack.
Bracket simulation nodes with `enter_simulation` and `leave_simulation`.
Use `pending_events(V, P)` to extend the pack, `kind_events(scope, kind,
pending)` to resolve all handlers and `child_events(K, P)` to select the
pack forwarded to layout children. The pygame generator uses this API as
it visits each branch. The results
contain integer expressions and argument bounds independent of Python.
