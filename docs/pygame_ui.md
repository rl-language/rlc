# Showing games with pygame and in a browser

To try a complete example, run the following commands from the repository root with `rlc-pygame` on your path. Click an empty square to make a move. Press A to toggle the list of legal actions.

```bash
python -m pip install pygame
rlc-pygame tool/rlc/test/ui/tic_tac_toe_ui.rl -i tool/rlc/test --actions
```

For a web build, see [The browser](#the-browser). Both backends use the same scene description.

## Run a game

`rlc-pygame` opens a game window. Interactive scenes wait for clicks.
Scenes without clickable widgets play a random legal action every 15
frames. To enable autoplay explicitly, run

```bash
rlc-pygame game.rl --move-every 15
```

`--actions` shows the list of the legal actions beside the game, each
applied by a click, and the A key shows or hides it. `--screenshot
shot.png` saves the last frame, which together with `--frames` is handy
without a display (`SDL_VIDEODRIVER=dummy`).

The window is described by types. `stdlib/ui/scene.rl` describes a scene
independently of the library that draws it: the `map to_scene` rules give
each type of the game a kind, such as a label, a grid or a column. A
backend turns the scene into classes, one for each distinct widget of the
interface: `stdlib/ui/python_classes.rl` writes Python classes for pygame,
which build on the widgets of `rlc.pygame_ui.base`, and
`stdlib/ui/javascript_classes.rl` writes JavaScript classes that draw on a
browser canvas (see [the browser](#the-browser)). Both share
`stdlib/ui/widget_classes.rl`. The interpreter, with `ui/pygame_entry.rl`
or `ui/canvas_entry.rl` added to the command line, writes the module, whose
`build` is the class of the whole game. Each frame the root widget receives
the game, and every container passes each child the part of the game it
shows.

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

using Mark = Cell<[Face{}, Face{text: "X", color: red}, Face{text: "O", color: blue}]>
using Turn = Label<Text{prefix: "player ", method: "current_player"}>

map to_scene:
    Game.board -> Column<Turn, Field<"slots">>
    Game.board.slots -> Grid2D
    Game.board.slots[Int][Int] -> Mark

map simulation_events:
    for<X, Y> Game.board.slots[Y][X] -> OnClick<GameMark, X, Y>
```

Then run `rlc-pygame game_ui.rl`. The kinds are configured by their
template arguments, which are values written as literals (see
[value template arguments](sphinx_doc/language-reference.md#value-template-arguments)), so you can print
the widget type selected at each path.

```rl
fun show() -> Int:
    static_print(type to_scene(Game.board))
    static_print(type to_scene(Game.board.slots[Int][Int]))
    return 0
```

```text
Column<Label<Text{prefix: "player ", method: "current_player"}>, Field<"slots">>
Cell<3, [Face{}, Face{text: "X", color: red}, Face{text: "O", color: blue}]>
```

`Field<"slots">` delegates widget selection to the field's own path.
The second call shows the widget for each element of that field.

| Kind | Widget |
| --- | --- |
| `Label<Text{prefix, method, suffix}>` | the value, or what its method `method` returns, between `prefix` and `suffix` |
| `EnumLabel` | the name of the member of an enum |
| `Cell<faces>` | a square showing one face for each value of a bounded integer or an enum, the first face for its smallest value |
| `Grid2D` | a matrix `T[Columns][Rows]` displayed with one grid row per inner array |
| `Grid<columns>`, `Grid<columns, kind>` | the elements of an array in rows of `columns`, with the kind of their type or with `kind` |
| `Layers<kinds...>` | children drawn over each other from the top left corner, the first at the bottom |
| `Scatter<"x", "y">`, `Scatter<"x", "y", kind>` | the elements of a vector or an array, each on the square of a grid at the column and row its fields `x` and `y` hold; drawn in `Layers` over a `Grid` |
| `Titled<"text", kind>` | a fixed text before the child |
| `Style<Sizes{cell, font, gap}, kind>` | the child with other sizes in pixels; the sizes left out, or given as `theme`, keep those of the theme |
| `Column<kinds...>`, `Row<kinds...>` | children stacked vertically or horizontally, each showing the whole value |
| `Field<"name">`, `Field<"name", kind>` | the field `name` of the value, shown with the kind of its type or with `kind` |
| `Fields<kinds...>` | every field after its name, each with the kind of its type |
| `NamedFields<["turn", "score"]>` | the fields listed, in that order, as `Fields` shows them |
| `ActionButtons<actions...>` | buttons made from the actions, see [buttons made from actions](#buttons-made-from-actions) |
| `LegalButtons<actions...>` | the same buttons, without those that are not legal now |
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
Both maps select cells by their simulation path. `Grid2D` infers the
dimensions from the array. The path captures the row first and the
column second. `GameMark` takes them in the opposite order, so the
handler passes `X, Y`.

* `for<I> Game.units[I]` captures the position of an element in its
  collection, and a widget of the element, or of anything inside it,
  passes it to the actions of its clicks. Each subscript of a nested
  array captures a separate index.
* `OnClick<GameMark, X, Y>` passes the column first and the row second.
  Argument names in the game do not matter. Use `Events<OnClick<...>,
  OnRightClick<...>>` for both buttons.
* `Button<"Pass", OnClick<GamePassTurn>>` is a text button with its click.
* An argument can be an `Int`, a `BInt`, a `Bool` or an enum. `Constant<0>`
  and `Constant<1>` give a `Bool`, as in
  `OnClick<GameGuardReroll, Constant<1>>`, and an enum is given by the
  index of its member.

Actions generate their types, as `GameMark`, when they are type checked.
`using` declarations, maps and functions can name them, and class fields
and actions cannot.
When generating the UI, the interpreter checks the action against the game,
the number of arguments and their types. At click time the topmost widget
under the pointer where the click is legal gets the event, so a unit
standing on a square does not hide the moves of the square. Out-of-range
arguments and illegal actions leave the game unchanged.

A green outline marks legal left clicks. An inset purple outline marks
legal right clicks. Hovering over an enabled target shows a blue outline.
Buttons with no legal click are dimmed. The UI checks legality again when
you click.

The renderer evaluates callback preconditions while drawing. Keep them
free of side effects and include any conditions that should disable the
target. A callback without a precondition stays available until the game
ends. The renderer cannot infer legality from checks inside its body.
When drawing directly from Python, pass the game state wrapper as
`draw(surface, root, state.state, ctx, state)` to enable feedback.

For custom logic, define a function in the UI file and attach it directly
to a widget. This example keeps `Mark`, replaces the cell rule in `to_scene`
and omits the `simulation_events` map.

```rl
fun click_tile(Game game, Int row, Int col) {game.score == 10}:
    game.score = 10 * row + col

map to_scene:
    for<X, Y> Game.board.slots[Y][X] -> WithEvents<Mark, OnRightClick<Callback<click_tile>, Y, X>>
```

The compiler resolves the free function named in `Callback<click_tile>`.
Overloads and template functions are rejected. The generator checks the
signature: it must take the game followed by one Int per argument and
return nothing. Dispatch checks the function precondition. Inside the
function, check each game action with `can` before applying it.

## Selecting, then acting

An action that takes two things, as a unit and its target, is given in two
clicks. `OnClick<Select<"unit">, I>` stores the value of `I` under the name
`unit`, and `Selected<"unit">` passes the stored value to an action:

```rl
map simulation_events:
    for<I> Game.board.units[I] -> Events<OnClick<Select<"unit">, I>, OnRightClick<GameShoot, Selected<"unit">, I>>

map to_scene:
    Board -> Row<Map, Button<"Overwatch", OnClick<GameOverwatch, Selected<"unit">>>>
```

A left click on a unit selects it, and an orange outline marks it. Clicking
it again clears the selection. A click that reads a selection is not legal
while nothing is selected, so the overwatch button stays dimmed until a
unit is chosen. The selection is kept by the interface, not by the game.

## Buttons made from actions

`ActionButtons<GameEndMove, GameTurn>` is a row of buttons titled after the
actions. The rules of `map input` say where the arguments come from:

```rl
map input:
    UnitArgType -> Selected<"unit">
    GameHeal.amount -> Constant<1>

map to_scene:
    Board -> Column<ActionButtons<GameOverwatch, GameGuard>, ActionButtons<GameTurn>>
```

A rule names the type of the argument, or its path in the action, which
wins over the type. An argument without a rule is a choice, `Values`, with
one button for each value: the members of an enum, "no" and "yes" for a
`Bool`, the numbers of a `BInt`. `act turn(UnitArgType id, Direction
direction)` gives the buttons "Turn left", "Turn right", "Turn up" and
"Turn down", each acting on the selected unit. `Choice<["low", "high"]>`
gives other names to the values. An action can have one choice, and an
`Int` always needs a rule. Write a `Button` by hand where another title is
better.

A button whose action is not legal stays in its place, dimmed.
`LegalButtons<GameMove>` takes the same actions and rules, and shows only
the buttons that are legal now. Use it for an action with many values of
which few are legal at a time, as a move to one of a hundred places.

Two `using` names of the same type, as two of `BInt<0, 4>`, are one type for
the rules. Use an enum, or a path, to tell them apart.

## The list of legal actions

`rlc-pygame --actions`, `run(root, state, actions=True)` in Python and
`run(build, state, canvas, { actions: true })` in JavaScript show beside
the game every action that is legal now, in columns, each applied by a
click. The A key shows or hides the list. It reaches the actions an
interface has no widget for, and lists what a widget would do. It needs
`enumerate` and `to_string` of the actions of the game, which programs
built for Python have, and which a program built for the browser has when
`stdlib/learn.rl` is compiled with it.

## Events on simulation types

Use `simulation_events` when the action belongs to a game value and
should follow changes to its presentation. A handler can also originate
at an ancestor, as `Game -> OnClick<GameFinish>`, and reaches the first
widget of its branches that takes clicks.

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
from 0 through 8. With nested arrays, as `Grid2D` shows, each subscript
binds a separate index and the handler can take them in either order.
Layout widgets add no steps.

A direct call like `to_scene(Stats)` has no enclosing path. Query
`to_scene(Game.player.stats.health)` to check a particular rule.

## Space Hulk

`tool/rlc/test/examples/space_hulk/ui.rl` is an interface where every
action of space hulk can be given with the mouse. It draws the units,
which the game keeps in a vector with their coordinates, over its map, an
array of 28 rows of 29 squares, with the orders beside them:

```rl
using Map = Style<
    Sizes{cell: 22, font: 20, gap: 1},
    Layers<Field<"map">, Field<"units">>
>

using Controls = Column<
    NamedFields<["turn_count", "current_player", "marine_killed", "gsc_killed"]>,
    ActionButtons<GameBeginMove, GameAssault, GameOverwatch, GameGuard>,
    ActionButtons<GameTurn>,
    ...
>

map input:
    UnitArgType -> Selected<"unit">

map to_scene:
    Game -> Field<"board">
    Board -> Row<Map, Controls>
    Board.map -> Grid2D
    Board.map[Int][Int] -> Tile
    Board.units -> Scatter<"x", "y">
    Unit -> Field<"kind">
    UnitKind -> Piece

map simulation_events:
    for<X, Y> Board.map[Y][X] -> OnClick<GamePlaceBlip, Call<spawn_index, X, Y>>
    for<I> Game.board.units[I] -> Events<OnClick<Select<"unit">, I>, OnRightClick<GameShoot, Selected<"unit">, I>>
```

A click on a spawn point places a blip, whose number `spawn_index` computes
from the square. A click on a unit selects it, the orders act on the
selected unit, and a right click on another unit makes the selected one
shoot it. The path `Board.map[Int][Int]` limits `Tile` to the squares of the
map, while other fields of type `BInt<0, 5>` keep their default. The tests
of the interface, `classes_ui.rl` and `canvas_ui.rl`, play it with random
clicks, and the first also checks along a random game that every legal
action has a click that does it.

![space hulk](images/space_hulk_ui.png)

## New kinds

A kind is a class of `ui.scene`, or of a program, with an overload of
`widget_of` in `ui.widget_classes` that returns its widget: a class, which
the backend declares once however many places use it. Any class that has
one can appear in a rule. `ActionButtons` is written this way, as a row of
buttons:

```rl
import ui.widget_classes

cls<Actions...> ActionButtons:
    Actions items...

fun<G, Language L, A> append_buttons(Emitter<G, L> out, A action, Vector<Emitted> widgets):
    for button in action_buttons(out.scope, action):
        let clicks : Vector<ResolvedClick>
        clicks.append(button.click)
        widgets.append(button_class(out, button.title, clicks, "a button of "s + s(type_name(A))))

fun<V, G, Language L, P, Actions...> widget_of(ActionButtons<Actions...> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    let widgets : Vector<Emitted>
    for name, action of kind:
        append_buttons(out, action, widgets)
    return widget_class("Row"s, container_body(out.language, children_of(widgets)), "actions"s)
```

`action_buttons(scope, action)` gives the title and the click of each
button of an action, and `resolve_click(scope, action, event, button)`
checks the click of any event against the game. `button_class` declares a
button named after its title, as `TurnLeftButton`, in whichever language
the backend writes: the same generator gives both the Python and the
JavaScript classes. `class_widget(value, out, expr, pending)` returns the
widget of a value with the kind its type maps to, which kinds that contain
others use for their children.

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
using Pick = Button<"Pick">

map to_scene:
    Game -> Field<"units", Grid<2>>
    Unit -> Pick

map simulation_events:
    for<I> Game.units[I] -> OnClick<GamePick, Get<I, "id">, Add<I, Constant<1>>, Constant<90>>
```

For the second unit with id 7 this passes `(7, 2, 90)`. `I` is the
zero-based position. `Get<I, "id">` reads the field `id` of the element
`I` captured, even when the target is inside another widget. The field
must be an Int or BInt. The widget reads it again on each click,
including after a reset or a change in collection order.

`Constant<N>` supplies an integer and `Add<A, B>` sums two expressions.
They can be nested and work with both actions and function callbacks.

`Call<F, args...>` supplies what the function `F` of the UI file returns. It
takes the game followed by one Int per argument and returns an Int:

```rl
fun spawn_index(Game game, Int x, Int y) -> Int:
    ...

map simulation_events:
    for<X, Y> Board.map[Y][X] -> OnClick<GamePlaceBlip, Call<spawn_index, X, Y>>
```

The click is legal when the action accepts the result, so `F` can return a
number out of the bounds of a `BInt`, as -1, where there is nothing to do.
The renderer calls `F` while drawing, so keep it free of side effects. A
`Call` can be an argument of another one, but not of `Add`.

## Checking interactions without a renderer

Import `ui.inspect` and call `resolve_scene(game)` from an interpreter
entry point. It walks the built-in scene containers in tree order and
returns a vector of interactive targets. Each target records its widget
type name, the enclosing index names and the resolved clicks. It also
resolves the named indices of `Index<"x">`, as `Grid<3, X, Y>` binds them,
which the backends refuse in favour of path captures. A collection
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
pack forwarded to layout children. The class generators use this API as
they visit each branch. The results contain integer expressions and
argument bounds independent of the language.

## The browser

`stdlib/ui/canvas_entry.rl` writes the interface as a JavaScript module of
classes that build on `stdlib/ui/canvas/base.mjs` and draw on a canvas.
The game itself runs as WebAssembly, with the wrapper that
`rlc --javascript` writes (`tool/rlc/test/wrappers/javascript`):

```bash
rlc game_ui.rl stdlib/ui/canvas_entry.rl -i stdlib --interpret=emit_ui -o ui.mjs
```

```js
import createModule from "./module.mjs";
import * as rl from "./game.js";
import { build } from "./ui.mjs";
import { gameState, run } from "./base.mjs";

await rl.load(createModule);
const state = gameState(rl, rl.play());
run(build, state, document.getElementById("canvas"), { actions: true });
```

`module.mjs` is the program compiled by emcc, and `tool/rlc/test/wasm_build.py`
builds it with its wrapper. `tool/rlc/test/canvas_drive.cjs` plays such a
page in headless Chromium.
