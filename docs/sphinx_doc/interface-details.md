# Interfaces: the details

This page is for when the [guide](game-interfaces.md) isn't enough. You don't need
to read it from top to bottom.

* **Playing:** [edit a running interface](#editing-a-running-interface), [start faster](#start-faster), [chance and other
  players](#chance-and-other-players), [one screen for
  everyone](#one-screen-for-everyone), [make a video](#make-a-video),
  [the browser](#the-browser)
* **Rules:** [clicks](#clicks), [arguments](#arguments-of-an-action),
  [buttons](#buttons), [functions](#functions), [positions](#positions),
  [places](#places)
* **Extending:** [your own widget](#your-own-widget), [errors](#report-an-error),
  [tests](game-interfaces.md#check-it-without-a-window)
* **Example:** [Space Hulk](#a-large-example)

## Editing a running interface

Save `game_ui.rl` or one of its imports to refresh the window while you play.
`rlc-pygame` keeps the current game position and skips the standard library.
With `--ui ui.py`, it watches only `ui.py`. If an edit fails to build or draw,
the window keeps the previous interface and the terminal shows the error.

Restart to pick up changes to game logic, native functions or data types.
Use `--no-watch` to disable reloading. Video recording always uses one interface.

### Jump to a rule

Run `rlc-pygame game_ui.rl --editor` and hold Ctrl over a widget. The outline
and tooltip identify the widget, its path and its source location. Ctrl+left-click
opens the matching scene rule. Ctrl+right-click opens the event rule, preferring
the left button, then the right button, then hover. For generated action buttons,
both clicks open the `ActionButtons` or `LegalButtons` list that supplies the click.
If the list cannot be located in the scene rule's file, the editor opens the
scene rule. Inspection clicks never play a move.

For example, to open Vim in a terminal and jump to the rule, run

```bash
RLC_EDITOR=vim rlc-pygame game_ui.rl --editor
```

The runner checks `RLC_EDITOR`, `VISUAL` and `EDITOR` in order. Vim, Neovim,
GVim and VS Code support line and column navigation. Other editors and the
system default application receive the file path only.

Vim and Neovim with timer and JSON support reuse the session launched by this
game, including across UI reloads. Return to normal mode to follow a pending
jump. Unsaved buffers remain open. After you quit Vim, the next click starts a
new session. VS Code uses its most recently active window. The tooltip uses
the regular UI font size and wraps long paths.

Only `--editor` loads the `pygame_editor` generator with source locations.
It works with `--no-watch` and requires RLC source rather than a prebuilt
`--ui` file or a `--video` recording.

## Start faster

`rlc-pygame game_ui.rl` compiles the game every time. To compile it only once,
do it yourself:

```bash
rlc game_ui.rl --entry=learn --shared -O2 -o lib.so
rlc game_ui.rl --entry=learn --python -o wrapper.py
rlc game_ui.rl --interpret=pygame -o ui.py
```

Then start it with:

```bash
rlc-pygame wrapper.py --ui ui.py
```

The three commands make the compiled game, its Python module and its interface.
**What is `--entry=learn`?** Despite its name, you need it here even if you train
nothing. It adds the function that lists the legal moves. The window uses that list
for random moves, for other players and for the A key. `rlc-pygame game_ui.rl` adds
it by itself.

If the action of the game is not called `play`, add `--action=NAME` to all four
commands.

Run the three commands again after each change. In a CMake project,
`rlc_add_pygame` does it for you.

## Chance and other players

When `get_current_player` returns -1, chance has the turn. The window plays a
random legal action after a short pause. Use `--delay` to change the pause, and
`--no-chance` to choose the outcome with the mouse.

`--player` gives a seat to a program:

```bash
rlc-pygame game_ui.rl --player 1=random
```

| Player | Who plays |
| --- | --- |
| `random` | random moves |
| `network.pt` | a network trained with `rlc-learn` |
| `bots.py:choose` | a Python function. It gets the state and returns one of `state.legal_actions` |
| `rl:choose` | a function written in Rulebook. It also works in the browser |

This is a player written in Rulebook. It makes the last legal action it finds:

```rl
import action

fun choose(Game game, Int player, Int random) -> AnyGameAction:
    let best : AnyGameAction
    for action in enumerate(best):
        if can apply(action, game):
            best = action
    return best
```

* `game` is a copy, so the function can try moves on it with `apply`.
* `random` is a random number, zero or more. Use it as in `random % 6`.
* The copy also has what is hidden from this player. A fair player doesn't look.

A scene with nothing to click plays random moves by itself. `--move-every 15`
does it for any scene, once every 15 frames.

## One screen for everyone

With `--hotseat`, players share a screen. When the turn changes, the screen is
covered until the next player presses **Ready**. The game needs
`get_current_player`, and secrets must be in a `HiddenInformation` or an
`OwnerOnly`.

## Make a video

```bash
rlc-pygame game_ui.rl --video game.mp4 --show-clicks
```

This plays a whole game without opening a window. It needs the program `ffmpeg`.
Seats without a `--player` play random moves. `--show-clicks` draws a mouse that
clicks each move. A move that has no click in your interface is shown without the
mouse.

For a single picture, use `--screenshot shot.png --frames 30`. On a computer
without a screen, also set `SDL_VIDEODRIVER=dummy`.

## The browser

The rules you wrote also work in a web page. The game runs there as WebAssembly.
This writes the interface as a JavaScript module:

```bash
rlc game_ui.rl --interpret=canvas -o ui.mjs
```

`--interpret=canvas_editor` writes the same module with the source position of
the rules behind each widget. Set `sources = []` on the `Context` before the first
frame, and `sourceAt(ctx, [x, y])` of `base.mjs` answers with the scene rule of
the innermost widget there, or with the event rule if its last argument is
`true`. For a generated button, `list` names the `ActionButtons` or
`LegalButtons` that it comes from, and `path` its action.

The page also needs the game itself and its wrapper. `module.mjs` is the program
compiled with emcc, `game.js` is what `rlc --javascript` writes, and `base.mjs` is
in `stdlib/ui/canvas`.
[wasm_build.py](https://github.com/drblallo/rlc/blob/master/tool/rlc/test/wasm_build.py)
shows the commands.

You can compile the game in the
same run, and leave out all functions that neither the interface nor you call. That
makes large games compile faster and load faster:

```bash
rlc game_ui.rl --interpret=canvas --interpret-output=ui.mjs --export-only=play --target=wasm32-unknown-emscripten --compile -O2 -o game.o
```

If a player is `"rl:choose"`, add `choose` to the names.

The page then does:

```js
import createModule from "./module.mjs";
import * as rl from "./game.js";
import { build } from "./ui.mjs";
import { gameState, run } from "./base.mjs";

await rl.load(createModule);
const state = gameState(rl, rl.play());
run(build, state, document.getElementById("canvas"), { actions: true });
```

The last argument of `run` has the options:

| Option | What it does |
| --- | --- |
| `actions` | lists the legal actions |
| `players` | gives seats to programs: `{ 1: "rl:choose", 2: "random", 3: (state, legal) => legal[0] }` |
| `chance: false` | lets the mouse choose what chance does |
| `delay` | milliseconds before a move of chance or of a program |
| `viewer` | who looks |
| `assets` | the URL of the folder of the pictures |
| `animations: false` | plays no animations |
| `theme` | other colors and sizes |
| `random` | replaces `Math.random` |

Compile the game with `--entry=learn` if you want chance, other players or the list of
actions. [Start faster](#start-faster) says why.

In a browser, the whole game is in the memory of the page. `viewer` hides secrets
from the screen, but not from someone who inspects the page.

## Clicks

`OnClick` is for the left button, `OnRightClick` for the right one and `OnHover`
for the mouse passing over. `Events` holds more than one.

If things overlap, the click goes to the one on top that has a legal move. A soldier
on a square doesn't block the click of the square.

**The same click for different actions.** `FirstLegal` makes the first action that
is legal:

```rl
FirstLegal<OnClick<GameMoveTo, X, Y>, OnClick<GameDeployAt, X, Y>>
```

**An action chosen by a function.** `ActionFrom` calls a function that returns the
action:

```rl
fun action_on(Game game, Int row, Int column) -> AnyGameAction {game.is_square(row, column)}:
    ...

map simulation_events:
    for<X, Y> Game.board.slots[Y][X] -> OnClick<ActionFrom<action_on>, Y, X>
```

The function runs while drawing, to know what is legal, so it must not change the
game. Nothing can be clicked while its precondition is false. It can't be an
overloaded or a template function.

**A click on one widget.** Rules in `simulation_events` belong to a value of the
game. `WithEvents<widget, OnClick<...>>` gives a click to one widget instead, inside
`to_scene`.

### Which widget gets the click

The value may be shown by several widgets, one inside the other. The click goes to
the first that can take it. If there is none, or more than one side by side, RLC
reports an error at your rule. Use `WithEvents` to choose one.

`Switch`, `Square`, `Ring`, `Filled`, `Disc`, `PictureOf`, `Framed` and `Button` take clicks. To
let another widget take them, write a function `_is_clickable` for it. Here
`Portrait` is a widget named with `using`:

```rl
fun _is_clickable(Portrait kind):
    return
```

A widget can have only one click for each mouse button.

## Arguments of an action

In `OnClick<GameMark, X, Y>`, the arguments follow the order of the action. Each
can be:

| Argument | What it gives |
| --- | --- |
| `X` | a position taken from the left side of the rule |
| `Constant<1>` | always the same number. For a `Bool` use 0 or 1, for an enum the position of its value |
| `Selected<"name">` | what the player selected |
| `Get<I, Unit.id>` | the field `id` of the element at position `I` |
| `Add<I, Constant<1>>` | a sum |
| `Call<function, X, Y>` | the `Int` that a function returns for the game and these arguments |

For example, in a list whose second unit has the id 7, a click on it passes
`(7, 2, 90)`:

```rl
map simulation_events:
    for<I> Game.units[I] -> OnClick<GamePick, Get<I, Unit.id>, Add<I, Constant<1>>, Constant<90>>
```

* An action can take a number, a `BInt`, a `Bool`, an enum or a class made of
  these. For a class `Position` with `x` and `y`, give two arguments, `X, Y`.
* It can't take a class that holds a list or a text.
* The function of a `Call` can return a number that isn't legal, such as -1, to say
  that there is nothing to do. A `Call` can't be inside an `Add`.

## Buttons

`map argument` says where the arguments of a button come from. A rule can name one
argument, or a type:

```rl
map argument:
    UnitArgType -> Selected<"unit">
    GameHeal.amount -> Constant<1>
    GameMoveTo.where.x -> Constant<3>
```

An argument without a rule is a choice, with one button for each value. An action
can have one choice. An `Int` always needs a rule, since it has too many values.

* `map value_titles` gives other names to the values, from the smallest:

  ```rl
  map value_titles:
      GameBet.amount -> Titles<["low", "high"]>
  ```

* `map button_content` replaces the text of a button. It can also show the value the
  button stands for:

  ```rl
  map button_content:
      GameWait -> Caption<"Stay in the harbor">
      GamePlay -> Field<GamePlay.card, PictureOf<"cards/{}.png", 120, 190>>
  ```

* Two `using` names for the same type count as one type. Name the argument instead,
  or use an enum.

## Functions

The functions of `Computed`, `When` and the others take the value that is shown, or
the whole game. If one has a precondition, nothing is shown while it is false.

Pass a free function by name or a method by its qualified name. For example,
replace the old `Text.method` option with
`Computed<Board::current_player, Label<Text{prefix: "Player "}>>`.
The board supplies the receiver. The method must be unique on its class
and both the class and method must be non-generic.

**Know who looks.** Add an `Int` at the end to get the viewer. In a `ComputedFor` it
comes after the other arguments:

```rl
fun turn(Game game, Int viewer) -> String:
    if game.current == viewer:
        return "your turn"s
    return "wait"s
```

It is the number of the player, -1 for someone who sees no secrets, or -2 for
someone who sees them all. A function can read any secret, so check the viewer
before you return one.

The legal moves that are shown are always those of the player who has the turn. They
can reveal the cards of that player to someone else who looks at the same screen.

**Click on what a function returns.** Start the rule from the type it returns. This
makes a button for each order:

```rl
cls Order:
    String text

cls Orders:
    Vector<Order> list

fun orders(Game game) -> Orders:
    ...

map to_scene:
    Game -> Computed<orders, Field<Orders.list, List<Framed<Field<Order.text>>>>>

map simulation_events:
    for<I> Orders.list[I] -> OnClick<ActionFrom<order_of>, I>
```

## Positions

`PlacedAt` and `ActionSpotsAt` ask a function for a pixel, counted from the top left
corner. The function returns a class with fields `x` and `y`.

* For `PlacedAt`, it takes the game and the position in the list. While its
  precondition is false, that element isn't shown.
* For `ActionSpotsAt`, it takes the game and the arguments of the action.
* Things at the same pixel are put side by side. To draw them over each other,
  write `Stacked<PlacedAt<at, widget>>`.
* For a list inside a list, `EveryIndex<PlacedAt<model_at, widget>>` passes
  both positions, as in `fun model_at(Game game, Int unit, Int model) -> Pixel`.

[harbor_ui.rl](https://github.com/drblallo/rlc/blob/master/tool/rlc/test/ui/harbor/harbor_ui.rl)
is a complete game on a picture.

## Places

The left side of a rule can go deep, as `Game.player.stats.health`. RLC tries the
whole place first, then shorter ones such as `Stats.health`, and last the type,
`Int`.

```rl
map to_scene:
    Stats.health -> Label<Text{prefix: "HP "}>
    Stats.ammo -> Label<Text{prefix: "Ammo "}>
```

* `[Int]` matches any position. `for<I> Game.units[I]` also gives it a name.
* Each `[]` gives one position. An array of nine elements shown with `Grid<3>` gives
  a number from 0 to 8, not a row and a column.
* Use a path starting at the value the widget receives. For example, on a
  `Board`, use `Field<Board.slots>`. For a list of units use
  `Scatter<Unit.x, Unit.y>`. Each selector names one field.
* To select multiple fields in order, use `NamedFields<Unit.health, Unit.ammo>`.
  To follow a nested field, use `Field<Game.board, Field<Board.slots>>`.
* The generator checks both the owning type and the field. Selection keys such
  as `Selected<"unit">` belong to the UI and can be named independently.

## Your own widget

A widget is a class with a function `emit`, which writes its code in Python and in
JavaScript. You only need the language you use. This is a bar for a number, from
`tool/rlc/test/ui/new_kind.rl`:

```rl
import ui.scene
import ui.emittable

# A bar whose length says how large a number is between 0 and Max.
cls<Int Max, Int Width> Bar:
    Bool unused

fun<Int Max, Int Width> _is_drawable(Bar<Max, Width> kind):
    return

gen python_bar(Int most, Int width):
    """
    def measure(self, value, ctx):
        return (@width@, 12)

    def draw(self, surface, value, ctx):
        surface.fill(ctx.theme.cell, self.rect)
        filled = self.rect.w * max(0, as_number(value)) // @most@
        surface.fill("green4", (self.rect.topleft, (filled, self.rect.h)))
    """

gen javascript_bar(Int most, Int width):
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

fun<G, Language L, V, C, P, Int Max, Int Width> emit(Emitter<G, L> out, Bar<Max, Width> kind, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Node", "bar")
    if is_python(out):
        add_text(out, made, python_bar(Max, Width))
    else:
        add_text(out, made, javascript_bar(Max, Width))
    return made

map to_scene:
    Game -> Field<Game.health, Bar<10, 100>>
```

* `_is_drawable` lets you put the bar inside `Column`, `Field` and the other widgets.
  It does nothing else.
* `measure` returns the size of the widget, or `None` (`null` in JavaScript) to show
  nothing.
* `draw` draws the value inside `self.rect`. `ctx.theme` has the colors and sizes,
  and `ctx.state` the game.
* `emit` returns the class. `out` is the file that is being written, and `cursor`
  is the place in the game that the widget shows.
* `widget_class(out, base, name)` starts the class. `base` is a class of
  `rlc.pygame_ui.base` or of `ui/canvas/base.mjs`. `"bar"` is what its parent calls
  it.
* `add_text` adds methods to the class. `add_field(out, made, "radius", "20")` adds
  `radius = 20`, in either language.
* To let the bar take clicks, write `_is_clickable` for it too.
* To arrange children in a new way, derive from `Container` and define `arrange`,
  which returns the size, and `place`, which places the children in `self.shown`.
* `ActionButtons`, in `stdlib/ui/emit_actions.rl`, is an example that makes a
  widget out of others.

### Show it as text

`--interpret=show` writes `(no show function)` beside a widget that it doesn't know. Write a
`show` to say how large it is and what one sees:

```rl
import ui.show

fun<G, A, V, C, P, Int Max, Int Width> show(Screen<A> screen, G game, Bar<Max, Width> widget, V value, C path, P pending) -> Bool:
    screen.size(Width, 12)
    screen.describe("Bar "s + value_text(value) + " of "s + to_string(Max))
    return true
```

It returns `false` when there is nothing to see. A widget with others inside shows them
first, and then gets a size around them. See the `show` of `Row` in `stdlib/ui/show.rl`.

### Draw from Python

A program that calls `draw` itself passes the state too, to get the borders of
what can be clicked: `draw(surface, root, state.state, ctx, state)`. Call
`animate(ctx, state)` once to play the animations. If you change `state.state`
without `state.step`, add 1 to `state.version`.

## Report an error

A widget can check how it is used, and report the mistake at the rule of the user:

```rl
import diagnostics

let location = source_location(events(K))
error_at(location, "invalid event")
```

`source_location` gives the file, line and column of the rule that chose a type.
`error_at` prints the message there and stops.

To write a new backend, read [](interface_generation.md) first.

## A large example

[ui.rl of Space Hulk](https://github.com/drblallo/rlc/blob/master/tool/rlc/test/examples/space_hulk/ui.rl)
is an interface where every action can be made with the mouse. Units are drawn over a
map of 28 rows of 29 squares, with the orders beside it. It mostly uses what the guide
shows: `Layers`, `Scatter`, `ActionButtons` and a selection.

![The map of Space Hulk with the orders beside it](imgs/ui/space_hulk.png)
