# Unreleased

## Arithmetic compatibility

Multiplication, division and remainder now group from left to right at the
same precedence. For example, `24 / 6 / 2` evaluates to 2. Through 0.5.1
it evaluated to 8. Write `24 / (6 / 2)` to retain that result. Check mixed
chains in random number calculations, board indexing and scoring before
replaying stored games.

## Actions that use other actions

The compiler no longer crashes when an action uses, directly and through
another action, one that is type checked later. It depended on the order of
the actions, and so of the imports: files with actions can now import the
same file, in any order.

## Animations

An interface can show something for a moment when an action is made, with the
kind `Animation`, in the window and in the browser. See
[the interface](docs/pygame_ui.md#animations).

## Videos of games

`rlc-pygame game_ui.rl --video game.mp4` writes a game that programs play to a
video, and `--show-clicks` draws the mouse that would make their moves. It needs
the program `ffmpeg`. See [the interface](docs/pygame_ui.md#run-a-game).

## Traces of actions

`parse_actions` no longer drops the last action of a binary trace when it has no
arguments. The format did not change, so traces written before are now read
whole. This is also what `Program.parse_actions_from_binary_buffer` and
`python/disassembly.py` read.

## Reading numbers from bytes

Compiled programs read back wrong an `Int` or a `Float` with a byte of 128 or
more, such as 128, which became -128, or 0.1. This broke saved states that hold
such numbers, and traces of games with more than 128 kinds of actions. What was
written is right, and can now be read.

Reading a list from bytes now replaces what it had, as reading it from text does.
It added to it, so that loading a saved state into a game that had started, as
`load_byte_vector` does in Python, doubled the lists that the game starts with.

## Lists of constants

Writing to an element of a variable that starts as a list of constants, as
in `let a = [1, 2]`, no longer crashes compiled programs.

## Template parameters with values

The type of a value parameter, as in `cls<Color C>`, can now be another name
of an alternative, as in `using Color = Named | Rgb`. The compiler crashed,
or did not find the functions that take that type.

## rlc-test

`rlc-test --interpret` runs the tests with the interpreter instead of
compiling them, which starts a few tests of a large program much sooner, and
`--filter` runs only those with a regular expression in their name.

## Interpreting programs that are not trusted

`rlc --interpret --safe` stops a program that tries to use anything but memory
and its output. For now this is `load_file`, and `error_at` for a file that is
not of the program, whose line was shown.

## Compilation time

Large programs compile about three times faster without `-O2`. Part of it
comes from LLVM's fast instruction selection, which programs compiled
without `-O2` now use as those of `clang -O0` do: they run slower than
before. Compile with `-O2` where the speed of the program matters.

## Vectors

A new `Vector` has room for one element instead of four, and a copy is
filled in one pass. Interfaces are generated in about half the time.

Appending an element of a vector to the same vector, as in
`units.append(units[0])`, read freed memory when the vector had to grow.

## Generators

The interpreter, which runs the generators of interfaces, remembers what it
finds out about types: a large interface takes a third less time.

A `break` or `continue` in a `for` loop no longer destroys the variables
declared before the loop when the program is interpreted.

## Python scripts

Calling a function with many overloads, as `can_apply` of a game with many
actions, no longer tries one after the other.

`State.step` raises `ValueError` on an action that is not legal, instead of
printing it and going on.

## Interfaces

`map simulation_events` can give clicks to what a `Computed` function
returns, with paths that start at its type: `for<I> Orders.list[I] -> ...`.
A list type of the game is shown as a list after a rule for its elements in
`map scene_element`.

`ActionSpots` and `ActionSpotsAt` look at their targets only while the game
waits for their action. `State.waits_for` tells the same to Python programs.

`Tooltip` shows a kind beside the mouse while it rests on a widget with
`OnHover`.

New in `ui.scene`: `Wrap`, `PlacedAt`, `ActionSpotsAt`, fonts in `Style`,
and functions that take the viewer. Seats can be given to players written in
Rulebook, with `--player 1=rl:choose` or `players: { 1: "rl:choose" }`.

The arguments of an action can be classes of numbers: a click, a button and
a target of `ActionSpots` give the numbers inside them in order.
`FirstLegal` puts several clicks on one button of the mouse, and
`EveryIndex` gives the functions of a `Placed` the indices of the enclosing
collections.

`Disc` is a circle with a radius that a function returns and a child at its
center, `Filled` a rectangle, `Framed` shows any kind as a button, and
`Polygon` draws the shape whose corners a function returns.
`Unmarked` hides the marks of what can be clicked. `Sizes` has the `color` of
the texts. A backend of your own needs `filled_body`, `disc_body`
and `polygon_body`.

`map to_theme` gives a game its colors. `Boxed` draws a panel around a
child, or gives it a size, and `Paragraph` breaks a text into lines.
`ComputedFor` shows what a function returns for a selection, and `OnHover`
selects what is under the mouse. Circles and round corners are smooth in
pygame, and sharp in a browser with a dense screen, where the page can show
the canvas in another size. A game that has a type or function named as the
new kinds must rename it. A backend of your own needs `theme_body`,
`paragraph_body`, `boxed_body` and `result_body`, and `module_text` receives
the theme.

`rlc-pygame wrapper.py --ui ui.py` shows a game that was built before,
without the compiler. `rlc_add_pygame` builds these files, so its targets
only compile the game after a change.

Generators that write a `Placed` or a `Spot` of their own now give
`placed_body` and `spot_body` the code of a position instead of two names.
