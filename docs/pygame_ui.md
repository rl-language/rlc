# Showing games with pygame and in a browser

To try a complete example, run the following commands from the repository root with `rlc-pygame` on your path. Click an empty square to make a move. Press A to toggle the list of legal actions.

```bash
python -m pip install pygame
rlc-pygame tool/rlc/test/ui/tic_tac_toe_ui.rl -i tool/rlc/test --actions
```

For a web build, see [The browser](#the-browser). Both backends use the same scene description.

## Pass a shared screen between players

Use `rlc-pygame game_ui.rl --hotseat` with a game that defines
`get_current_player(Game)`. At a seat change the launcher clears click
targets and shows a fixed cover. The next player presses **Ready** to set
the viewer. The game must still use `OwnerOnly` for private content.
The terminal display has no viewer. Keep it safe for everyone.
## Run a game

`rlc-pygame` opens a game window. Interactive scenes wait for clicks.
Scenes without clickable widgets play a random legal action every 15
frames. To enable autoplay explicitly, run

```bash
rlc-pygame game.rl --move-every 15
```

Given a source file, `rlc-pygame` compiles the game and generates its
interface at each launch. Build them once to start at once afterwards:

```bash
rlc game_ui.rl $STDLIB/learn.rl --shared -O2 -o lib.so
rlc game_ui.rl $STDLIB/learn.rl --python -o wrapper.py
rlc game_ui.rl $STDLIB/ui/pygame_entry.rl --interpret=emit_ui -o ui.py
rlc-pygame wrapper.py --ui ui.py
```

`$STDLIB` is the directory `lib/rlc/stdlib` of the installation. The three
files must come from the same sources. `rlc_add_pygame` of the CMake package
builds them, and only after a change. Pictures are looked for next to the
file given, so give `--assets` when they are not next to the wrapper.

`--actions` shows the list of the legal actions beside the game, each
applied by a click, and the A key shows or hides it. `--screenshot
shot.png` saves the last frame, which together with `--frames` is handy
without a display (`SDL_VIDEODRIVER=dummy`).

A game with chance, whose `get_current_player` returns -1 when nobody
decides, plays those turns by itself, at random and after a short pause
(`--delay`, in frames). `--no-chance` leaves them to the mouse, to choose
the outcomes. `--player` gives a seat to a program, and while a
program or chance has the turn nothing can be clicked:

```bash
rlc-pygame game_ui.rl --player 1=random
rlc-pygame game_ui.rl --player 1=network.pt --viewer 0
rlc-pygame game_ui.rl --player 0=bots.py:choose --player 1=bots.py:choose
rlc-pygame game_ui.rl --player 1=rl:choose
```

`--video game.mp4` writes a whole game to a video, faster than it would be
played and without opening a window. The seats without a `--player` play at
random, and `--frames`, `--fps`, `--delay` and `--seed` work as in the window.
It needs the program `ffmpeg`, and stops at once when it is not installed.
With `--show-clicks` a mouse is drawn that clicks what a person would for each
move:

```bash
rlc-pygame game_ui.rl --video game.mp4
rlc-pygame game_ui.rl --player 0=bots.py:choose --video game.mp4 --show-clicks --delay 8
```

Programs choose actions and not clicks, so each click is looked for in the
frame: it is the one that makes the same action, or one that selects something
followed by it. Moves of chance, and those that no such clicks make, are shown
without the mouse.

`network.pt` is a checkpoint of `rlc-learn`, and `bots.py:choose` a function
that receives the state and returns one of its `legal_actions`.

`rl:choose` is a function of the game, of the interface file or of a file
it imports, so the same player also works in [the browser](#the-browser):

```rl
import action

fun choose(Game game, Int player, Int random) -> AnyGameAction:
    let best : AnyGameAction
    for action in enumerate(best):
        if can apply(action, game):
            best = action
    return best
```

It receives a copy of the game, on which it can try moves with `apply`, the
player who has the turn, and a random number that is not negative, for
choices such as `random % 6`. With the same `--seed` it receives the same
numbers. The copy holds the hidden information of every player: a player
that should not cheat must not read what it could not know.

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
* `Vector` and `BoundedVector` become a `List`. A list type of the game, with
  `get` and `size` methods, can be shown as one after a rule such as
  `map scene_element: for<T> Deck<T> -> T`, which tells what its elements are;
* `BInt` shows its `value` field;
* `HiddenInformation` shows its `value` field to the player in its field
  `owner`, or to everyone when that is -1, as the observation of a trained
  player does; the others see nothing;
* `Hidden` shows nothing, since nobody knows its value;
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
| `Label<Text{prefix, method, suffix}>` | shows the value between `prefix` and `suffix`. A `BInt` displays its number. If you specify `method`, the label calls it on the original object and shows the result. |
| `EnumLabel` | the name of the member of an enum |
| `Cell<faces>` | a square showing one face for each value of a bounded integer or an enum, the first face for its smallest value |
| `Grid2D` | a matrix `T[Columns][Rows]` displayed with one grid row per inner array |
| `Grid<columns>`, `Grid<columns, kind>` | the elements of an array in rows of `columns`, with the kind of their type or with `kind` |
| `Layers<kinds...>` | children drawn over each other from the top left corner, the first at the bottom |
| `Scatter<"x", "y">`, `Scatter<"x", "y", kind>` | the elements of a vector or an array, each on the square of a grid at the column and row its fields `x` and `y` hold; drawn in `Layers` over a `Grid` |
| `Titled<"text", kind>` | a fixed text before the child |
| `Style<Sizes{cell, font, gap, face, weight, color}, kind>` | the child with other sizes in pixels, or another [font](#fonts) or color of the texts; what is left out, or given as `theme`, is that of the theme |
| `Wrap<width, kinds...>` | children side by side, continuing on another line after `width` pixels. The elements of a `List` and the buttons of a row, as those of `LegalButtons`, continue on the next line one by one, and other children stay whole |
| `Column<kinds...>`, `Row<kinds...>` | children stacked vertically or horizontally, each showing the whole value |
| `Field<"name">`, `Field<"name", kind>` | the field `name` of the value, shown with the kind of its type or with `kind` |
| `Fields<kinds...>` | every field after its name, each with the kind of its type |
| `NamedFields<["turn", "score"]>` | the fields listed, in that order, as `Fields` shows them |
| `Caption<"text">` | a fixed text |
| `Unseen` | nothing |
| `Picture<"map.png", width, height>`, `PictureOf<"cards/{}.png", width, height>` | a picture, see [pictures and places](#pictures-and-places) |
| `Ring<Circle{radius, width, color}>` | a circle with a line `width` pixels wide, or a filled one without `width` |
| `Disc<radius, Circle{width, color}, kind>` | that circle with `kind` at its center and the radius that the function `radius` returns, for the shown value or the game |
| `Polygon<corners, Stroke{width, color}>` | the shape whose corners the function `corners` returns, for the shown value or the game: a `Vector` or an array of a class with `Int` fields `x` and `y`, in pixels from its place. `width` is that of its line, or 0 to fill it. It takes no space, so it goes in `Layers` or in a `PlacedAt` |
| `Filled<Rectangle{width, height, color}>` | a filled rectangle, as a table under other `Layers` |
| `Boxed<Area{width, height, padding, radius, color, border, centered}, kind>` | `kind` in a rectangle of at least that size, for a panel or a card. Without a `color` it is only the space, as for the columns of a table |
| `Paragraph<width>` | the text of the value, continuing on another line after `width` pixels |
| `Framed<kind>` | `kind` on the background of a button, to click a `Computed` text or a picture |
| `Unmarked<kind>` | `kind` without the marks of what can be clicked now, for a part of the scene where that is nearly everything |
| `Tooltip<"name", kind>` | `kind` beside the mouse and over everything else, see [the unit under the mouse](#the-unit-under-the-mouse) |
| `Placed<x, y>`, `Placed<x, y, kind>` | the elements of a vector or an array, each centered at the pixel that the functions `x` and `y` give |
| `ActionSpots<action, x, y, kind>` | a target for each legal value of an action, at the pixel that `x` and `y` give |
| `PlacedAt<pixel, kind>`, `ActionSpotsAt<action, pixel, kind>` | the same with one function, which returns a class with fields `x` and `y` |
| `When<function, kind>`, `When<function, kind, otherwise>` | `kind` while the function returns true, see [showing part of the time](#showing-part-of-the-time) |
| `Computed<function, kind>` | `kind` showing what the function returns |
| `ComputedFor<function, kind, arguments...>` | `kind` showing what the function returns for the game and the arguments, see [the unit under the mouse](#the-unit-under-the-mouse) |
| `OwnerOnly<kind>`, `OwnerOnly<kind, otherwise>` | `kind` to the player in the field `owner` of the value |
| `LegalButtons<actions...>` | the buttons of `ActionButtons` that are legal now |
| `ActionButtons<actions...>` | buttons made from the actions, see [buttons made from actions](#buttons-made-from-actions) |
| `List<>`, `List<kind>` | the elements of a vector or an array, stacked vertically |

A `Face{text, color}` gives the text of a cell and its color: a `Palette`
member such as `red` or `blue`, `Rgb{r, g, b}`, or `none` for the color of
the theme. Omitted fields keep their default, so `Face{}` is an empty cell
in the color of the theme.

`Cell` is declared as `cls<Int Count, Face[Count] Faces> Cell`, and `Count`
is deduced from the faces given, so it prints as `Cell<3, [...]>`.

### Fonts

`Style<Sizes{face: "fonts/map.ttf", weight: bold, font: 32}, kind>` draws
the text of `kind` with a font. `face` is a file, read from the directory of
the pictures, or names of fonts of the computer, as `"Georgia, serif"`, of
which the first there is taken. A font that is missing is replaced by the
default one. `weight` is `regular` or `bold`.

### Colors

`map to_theme` gives a game its colors, in the window and in the browser:

```rl
map to_theme:
    Game -> Theme<Colors{
        background: Rgb{r: 17, g: 20, b: 27},
        text: white,
        button: Rgb{r: 47, g: 56, b: 73}
    }>
```

`active` marks what a click can act on, `secondary` what a right click can,
`hover` what is under the mouse and `selected` what is selected. The colors
left out are those of the default theme.

## Showing part of the time

Use `Placed<x, y, StackAtPoint, kind>` to center pieces at exactly the
same pixel, with later pieces drawn on top. Without `StackAtPoint` they
sit side by side.

A computed collection can use `Computed<marks, List<Field<"number", Label<Text{}>>>>`.
Its fields and indices refer to the returned collection. The clicks on what a
function returns are given by paths that start at its type. This makes a
button of each order that the function `orders` of the game returns:

```rl
cls Order:
    String text

cls Orders:
    Vector<Order> list

fun orders(Game game) -> Orders:
    ...

map to_scene:
    Game -> Computed<orders, Field<"list", List<Framed<Field<"text">>>>>

map simulation_events:
    for<I> Orders.list[I] -> OnClick<Callback<give_order>, I>
```

`When` and `Computed` call a function of the interface file, or of the
game, that takes the shown value or the whole game. The compiler finds the
function, so a wrong name is an error, and the generator checks what it
takes and returns.

```rl
fun is_sailing(Harbor board) -> Bool:
    return board.phase == Phase::sailing

fun guards_left(Harbor board) -> Int:
    return int(!board.guards[0].posted) + int(!board.guards[1].posted)

map to_scene:
    Harbor -> Column<
        When<is_sailing, Titled<"the die shows ", Field<"die">>, Caption<"rolling the die">>,
        Titled<"guards left ", Computed<guards_left, Label<Text{}>>>
    >
```

These functions can also take the viewer, as an `Int` after the value: the
player who looks, -1 for someone who only sees what everyone knows, or -2
for someone who sees everything. So can the functions that place things,
after their other arguments, to show a table from the side of each player:

```rl
fun turn(Game game, Int viewer) -> String:
    if game.current == viewer:
        return "your turn"s
    return "wait"s
```

What such a function returns is shown to that viewer. When it reads hidden
information, it must check that the viewer can see it, as `OwnerOnly` does.

What shows nothing takes no space, and leaves no gap in a `Column` or a
`Row`. Its clicks are not there either.

A `HiddenInformation` is shown to its owner only. The runtime knows who
looks: `--viewer 0` of `rlc-pygame`, `run(root, state, viewer=0)` in Python
and `run(build, state, canvas, { viewer: 0 })` in JavaScript. Without a
viewer only what everyone knows is shown, and `all` shows everything. When
`--player` leaves a single seat to the mouse, `rlc-pygame` shows what that
seat sees. This hides values from the screen, not from the program: in a
browser the whole game is in the memory of the page.
`OwnerOnly<Field<"value">, Picture<"back.png", 60, 90>>` shows the others
something else, and a rule such as
`for<T> Hidden<T> -> Field<"value">` shows what nobody knows.

The spots, the buttons and the list of legal actions are those of the
player who has the turn, whoever looks. They can tell what that player
holds, as the cards they may play, so two people who should not see each
other's cards need a program for one seat, or a scene that shows such
actions with `When`.

## Pictures and places

A game whose board is a picture places things at pixels, counted from the
top left corner of the picture. `Placed` and `ActionSpots` take no space,
so they lie over the picture in `Layers`:

```rl
fun place_x(Game game, Int place) -> Int:
    return PLACE_X[place]

fun ship_x(Game game, Int ship) -> Int:
    return PLACE_X[game.board.ships[ship].place.value]

using Map = Layers<
    Picture<"map.png", 520, 320>,
    Field<"ships", Placed<ship_x, ship_y>>,
    ActionSpots<GameSail, place_x, place_y, Ring<Circle{radius: 16, width: 4, color: orange}>>
>

map to_scene:
    Harbor -> Row<Map, LegalButtons<GameWait>>
    Harbor.ships[Int] -> Field<"captain", PictureOf<"ship_{}.png", 30, 30>>
```

* `PictureOf` puts the value in place of `{}`: a number, a text or the name
  of the member of an enum.
* The pictures are read from the directory of the interface file, or from
  `--assets`. `run` takes it as `assets`, which in a browser is a URL. A
  picture that is missing is drawn as a box with its name.
* The functions of `Placed` take the game and the position of the element.
  With a precondition, an element is not shown while it does not hold, as
  a piece that is not on the board.
* `PlacedAt` and `ActionSpotsAt` take a single function for both
  coordinates. It returns any class with `Int` or `BInt` fields `x` and `y`,
  as `fun ship_at(Game game, Int ship) -> Pixel`.
* `EveryIndex` before the kind gives the functions of a `Placed` or a
  `PlacedAt` the position of each enclosing element too, outermost first.
  With `Unit.models -> PlacedAt<model_at, EveryIndex, Token>`, the function
  is `fun model_at(Game game, Int unit, Int model) -> Pixel`.
* `ActionSpots` has a target for each legal value of the arguments, of any
  number of them, and none for what is not legal. Its functions take the
  game and the arguments of the action in order, as `Int`s. The rules of
  `map input` give arguments as for
  [buttons](#buttons-made-from-actions), such as the selected unit.
* A spot looks like its kind, which shows the action:
  `Field<"guard", PictureOf<"guard_{}.png", 18, 18>>` shows the argument
  `guard`. No green outline is added, and the outline under the mouse
  follows the kind, a circle for a `Ring`.
* Elements, or spots, at the same pixel are put side by side.

The legal actions are computed after each move, not in each frame. A Python
program that changes `state.state` without `state.step` adds 1 to
`state.version`, and in a browser `redraw` does it.

`tool/rlc/test/ui/harbor` is a small game with a picture, places, a die and
a secret for each player, whose interface is one file:

```bash
rlc-pygame tool/rlc/test/ui/harbor/harbor_ui.rl -i tool/rlc/test/ui/harbor --player 1=random
```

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
* An argument can also be a class of these, or of such classes. The click
  gives the numbers inside it in order, so `act move_to(Position where)`,
  whose `Position` has the fields `x` and `y`, is
  `OnClick<GameMoveTo, X, Y>`. Classes that hold vectors, arrays or
  alternatives, as `String`, cannot be given.
* `FirstLegal<OnClick<GameMoveTo, X, Y>, OnClick<GameDeployAt, X, Y>>` makes
  the first of its clicks that is legal, for a square that means different
  things at different times. Two clicks with the same button are an error
  without it.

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
`Int` always needs a rule.

A rule for a class gives its only number, as the one of `UnitArgType` does.
Without a rule for the class each of its fields has its own, which a path
can name, as `GameMoveTo.where.x -> Constant<3>`.

The rules of `map button_face` say what a button shows in place of
its title. The kind shows the action, with the value the button stands for:

```rl
map button_face:
    GameWait -> Caption<"Stay in the harbor">
    GamePlay -> Field<"card", PictureOf<"cards/{}.png", 120, 190>>
```

A button whose action is not legal stays in its place, dimmed.
`LegalButtons<GameMove>` takes the same actions and rules, and shows only
the buttons that are legal now. Use it for an action with many values of
which few are legal at a time, as a move to one of a hundred places.

Two `using` names of the same type, as two of `BInt<0, 4>`, are one type for
the rules. Use an enum, or a path, to tell them apart.

## The unit under the mouse

`OnHover<Select<"name">, value>` selects as soon as the mouse is over the
widget, and keeps the selection until it is over another one. `ComputedFor`
shows what a function returns for the game and for arguments, which are
those of a click, such as a selection. Together they describe the unit under
the mouse:

```rl
fun unit_card(Game game, Int unit) -> UnitCard { unit < game.board.units.size() }:
    ...

map to_scene:
    Game -> Row<Table, ComputedFor<unit_card, Fields<>, Selected<"looked">>>

map simulation_events:
    for<I> Game.board.units[I] -> Events<OnClick<Select<"unit">, I>, OnHover<Select<"looked">, I>>
```

Nothing is shown while nothing is selected, or while the precondition of the
function does not hold.

`Tooltip` shows its kind beside the mouse instead of in the scene, once the
mouse rests for a moment on a widget whose `OnHover` selects that name, and
until it leaves. It takes no space and no clicks, so it can be anywhere in the
scene:

```rl
map to_scene:
    Game -> Row<Table, Tooltip<"looked", ComputedFor<unit_card, Fields<>, Selected<"looked">>>>
```

## Animations

An `Animation<action, function>` shows something for a moment when an action is
made, as a shot that flies to its target. The function receives the game as it
is before the action, and the action, and returns what to show:

```rl
cls Pixel:
    Int x
    Int y

cls Shot:
    Pixel start
    Pixel end

fun shot(Game game, GameShoot action) -> Shot:
    ...

map to_scene:
    Game -> Layers<Table, Animation<GameShoot, shot>>
    Shot -> Layers<
        Lasts<400, Travels<"start", "end", Ring<Circle{radius: 4, color: yellow}>>>,
        Delayed<400, Lasts<250, Expands<"end", Circle{radius: 20, width: 3, color: orange}>>>
    >
```

What the function returns is shown with the kind of its type, as everything
else. A function that returns a vector or an array starts one animation for
each element, and one whose precondition does not hold starts none. The place
of the `Animation` in the scene says where its pixels start, which is the
top left corner of the `Layers` around it, and what it covers: the children
before it.

These kinds change with the time since the animation started:

| Kind | What it shows |
| --- | --- |
| `Lasts<milliseconds, kind>` | `kind` for that long, while its progress goes from 0 to 1000. What is not in a `Lasts` is not shown |
| `Delayed<milliseconds, kind>` | `kind`, that much later |
| `Travels<"start", "end", kind>` | `kind` going straight from the pixel in a field of the value to that in another |
| `Rises<"at", pixels, kind>` | `kind` going up from the pixel in a field, as a number of points |
| `Expands<"at", Circle{radius, width, color}>` | a circle that grows around the pixel in a field |
| `Follows<function, kind>` | `kind` at the pixel that `function` returns for the value and the progress, for any other path |

The game does not wait: the next moves can be made while an animation plays,
several can play together, and clicks go through them. They are kept by the
interface and not by the game, so playing without an interface, or on a copy
of the game, makes none. An action that a `Callback` makes inside the game is
not seen, only those of clicks, chance and players.

`rlc-pygame --no-animations`, `run(..., animations=False)` in Python and
`run(build, state, canvas, { animations: false })` in JavaScript show none.
A program that calls `draw` itself starts them with `animate(ctx, state)`.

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

A kind that draws something new writes the body of its class. This one,
from `tool/rlc/test/ui/new_kind.rl`, is a bar for a number:

```rl
import ui.scene
import ui.python_classes
import ui.javascript_classes

# A bar whose length says how large a number is between 0 and Max.
cls<Int Max, Int Width> Bar:
    Bool unused

gen bar_body(Python language, Int most, Int width):
    """
    def measure(self, value, ctx):
        return (@width@, 12)

    def draw(self, surface, value, ctx):
        surface.fill(ctx.theme.cell, self.rect)
        filled = self.rect.w * max(0, as_number(value)) // @most@
        surface.fill("green4", (self.rect.topleft, (filled, self.rect.h)))
    """

gen bar_body(JavaScript language, Int most, Int width):
    """
    measure(value, ctx) {
      return [@width@, 12];
    }

    draw(value, ctx) {
      const { x, y, w, h } = this.rect;
      ctx.g.fillStyle = ctx.theme.cell;
      ctx.g.fillRect(x, y, w, h);
      ctx.g.fillStyle = "green";
      ctx.g.fillRect(x, y, w * Math.max(0, as_number(value)) / @most@, h);
    }
    """

fun<Int Max, Int Width, V, G, P> widget_of(Bar<Max, Width> kind, V value, Emitter<G, Python> out, String expr, P pending) -> Emitted:
    return widget_class("Node"s, bar_body(out.language, Max, Width), "bar"s)

fun<Int Max, Int Width, V, G, P> widget_of(Bar<Max, Width> kind, V value, Emitter<G, JavaScript> out, String expr, P pending) -> Emitted:
    return widget_class("Node"s, bar_body(out.language, Max, Width), "bar"s)

map to_scene:
    Game -> Field<"health", Bar<10, 100>>
```

* `widget_class(base, body, attribute)` is a class that derives from `base`,
  a class of `rlc.pygame_ui.base` or of `ui/canvas/base.mjs`, with `body`,
  and which its parent calls `attribute`. The generator declares it, names
  it after the path it shows and adds the clicks on it. `gen` functions
  write the body in one language, and only the languages used are needed.
* `measure` returns the size of the widget, or `None` (`null`) when it
  shows nothing now. The parent then sets `self.rect`, and `draw` draws the
  value in it. `ctx.theme` has the colors and sizes, and `ctx.state` the
  game. A widget that is not a rectangle marks itself in `outline`.
* `declare(out, widget, name, doc)` declares a class that is not the widget
  itself, as those of the buttons above, and `children_of(widgets)` turns
  such classes into the children of a container.
* A widget that shows its children in another way derives from `Container`
  and defines `arrange`, which returns its size from `self.sizes`, and
  `place`, which places the children in `self.shown`.

The `action` of a clickable widget returns an action such as `GameMark`,
which `to_string` accepts. Functions that only take an `AnyGameAction` need
it converted: `any = module.AnyGameAction()`, then `any.assign(action)`.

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

The options of `run` are `actions`, `animations`, `theme`, `viewer`, `assets`, the URL of
the directory of the pictures, `delay`, the milliseconds before a move of
chance or of a program, and `players`, which gives seats to programs:
`{ players: { 1: "rl:choose", 2: "random", 3: (state, legal) => legal[0] } }`,
where `rl:choose` is a function of the game, as for `--player`. With `chance: false` its
outcomes are chosen with the mouse, as they are when the program is built
without `stdlib/learn.rl`, which chance, the other players and the list of actions need. `random`
replaces `Math.random` for chance and for the players.

A field with the name of a method of its class is `score_` in the wrapper,
and the interface finds it as `score`.

`module.mjs` is the program compiled by emcc, and `tool/rlc/test/wasm_build.py`
builds it with its wrapper. `tool/rlc/test/canvas_drive.cjs` plays such a
page in headless Chromium.
