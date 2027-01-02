# Unreleased

## Language server and formatter

* Paths are formatted in their short form, `Board.slots[Int]`, everywhere.
* Definition, hover, references, rename and completion work on the names
  written in types: classes, aliases, maps and the fields of paths, as in
  `let x : kinds(Board.one.health)`.
* Completion between the braces of a class, as in `Boxed<Area{padding: 15}, ...>`,
  gives its fields that have no value yet, and after `field:` the values that
  have a name: members of enums, classes, `true` and `false`.
* Completion of a template argument gives what its parameter accepts: the types
  that may implement its trait, as the widgets in `Boxed<Area{}, ...>`, the
  values of its type, or functions. It works while the file has an error too,
  and shows a type when it cannot tell.
* Renaming a type changes the patterns of maps too, and never a type of an
  imported file that is declared at the same line and column.
* Opening a file does not write a copy of it to `/tmp/last.rl`.
* The formatter keeps the aliases in the arguments of actions, the comments at
  the end of the line of an `act` and between the branches of `actions:`, and
  `Group<>`. Requirements that do not fit in 100 columns go on one line each.
  Blank lines stay where they were written, and none are added. Formatting a
  file twice gives the same file.
* The formatter does not lose comments any more: at the end of the line of a
  variable, a field, a constant, an alias, an `else` or a `return` without a
  value, and between the fields of an `enum`.
* A comment after `assert(condition, "message")` does not change the message.
* A half-written `can`, an `actions:` without options, and an `act<T>` without a
  name do not crash the language server.
* A statement written after a `return` does not stop the suggestions.
* Definition and hover on a call to a function received as an argument do not
  crash the language server.
* A file that ends after a `'`, and a field of an `enum` whose value is half
  written, do not break the language server.
* Completion after `act<`, `fun<`, `cls<` and `trait<` gives the traits. All but
  `act<` also give the types whose values can be a parameter, such as `Int`.
* A half-written function on types, such as `fun kind_of(type<Int> T)` without the
  `:`, does not crash the language server.
* `rlc-fuzz-lsp` edits programs and sends requests to the language server, to
  find what makes it crash.
* A type used as the size of an array, as in `Int[Ring]`, is an error. Before, it
  was accepted, or crashed the compiler.
* Completion gives the template action functions after `act name -> Type = `, and
  what the trait asks for after a value of type `T`, as in `fun<Deck T>`.
* An error in an imported file is shown at its `import`, with the file and the
  line it is in. Before, it was shown at that line of the open file.

## Template action functions

* Action functions can have template parameters, as in
  `act<T> round(frm T phase) -> Round:`. The line
  `act pick_round -> PickRound = round<Pick>` declares a copy, and the names that
  wrappers see. See
  [template action functions](docs/sphinx_doc/language-reference.md#template-action-functions).
* In them, `subaction` on a value that depends on a template parameter only
  evaluates it when it is not an action.
* An option of `actions:` that does not start with an `act`, and a `subaction`
  in a `for` loop, are errors. Before, they crashed the compiler or the program.
* `subaction` can use an action function that is written later in the file.
  Before, its actions were missing, or the compiler crashed.

## Traits with arguments

* A parameter of a template function, or of a template action function, can ask
  for a trait with arguments, as in `fun<Deck<Int> T> take(T deck)`. See
  [traits with parameters](docs/sphinx_doc/language-reference.md#traits-with-parameters).
* Such a trait without its arguments, as in `fun<Deck T>`, is an error where it is
  written. Before, it was accepted, but no call could use the function.
* A class cannot ask for a trait that has parameters. It is an error where the
  class is declared.
* A template function that returns one of its parameters, such as
  `fun<T> draw(Box<T> box) -> T`, can implement a function of a trait.

## Template arguments in calls

* The template arguments of a function can be written in a call, as in
  `make<Int>()`. They are needed for the parameters that the arguments do not
  tell, which are those only used in the result or in the body of the function:
  before, such a function could not be called. The ones that are not written are
  deduced. See
  [template functions](docs/sphinx_doc/language-reference.md#template-functions).
* The names of such instances in the wrappers include the arguments:
  `make_Int`.
* `f(a < b, c > (d))` is now read as a call of `a` with template arguments.
  Write `f((a < b), c > (d))` to compare.
* The formatter keeps the template arguments of a call. In the language server
  they are completed with what the parameter accepts, and definition, hover,
  references and rename work on them.
* An error in a type that is written twice is reported in both places.

## Preconditions

* A condition of an action can be a validator, a value of any type with a function
  `is_valid`. `validators_of` returns the ones of an action, for tools that look
  for legal arguments. See
  [validators](docs/sphinx_doc/language-reference.md#validators).
* `--fuzz-mode=legal` does not list the values of an argument when a validator of the
  action has a function `from_random` that makes one from bytes. See
  [actions with many values](docs/sphinx_doc/language_tour.md#actions-with-many-values).
* `rlc-random`, `--fuzz-mode=ui`, `--interpret=show` and `--interpret=play_ui` use
  `from_random` too, so they work with an action that takes an `Int`.
* `rlc-learn`, `rlc-play` and `rlc-probs` work with an action that takes an `Int`, if a
  validator has `from_random`. The network picks the bytes that it reads.
* `append_group_actions` and `policy_action_tables` leave out an action that cannot be
  listed. Before, they had it once, with 0 as the value of an `Int`.
* `from_random` can read at most as many bytes as its argument takes when it is saved.
  An argument without a maximum size, such as a `Vector` or a `String`, is an error at
  the start: use a `BoundedVector`. `max_byte_size_of` returns the maximum size.
* The compiler does not crash any more on a call, in a template, to a function of a
  trait that returns a type parameter of that trait.
* A condition of a function that is not a `Bool` is an error. It crashed the
  compiler before.
* A function `can_f` with the same arguments as a function or an action `f` that
  has a precondition is an error. Before, the program crashed the compiler with
  `-g`, and otherwise `can f()` called `can_f`. Every action counts as having a
  precondition.

## Wrappers

* A class without fields takes one byte in the C, Python and Ruby wrappers, as it
  does in the program. Before, the kind of an alternative made only of such
  classes was read from the wrong place, and the Ruby wrapper could not be loaded.

## Standard library

Bytes that were saved before cannot be read: `as_byte_vector` writes enums and
the kind of an alternative, as the one of an action, in one byte instead of
eight. Any number gives one of the kinds. `parse_actions` and
`parse_and_execute` stop at the first action that cannot be read.

These modules changed name or are gone:

* `serialization.to_hash` is `algorithms.hash`.
* `serialization.key_equal` is part of `algorithms.equal`. `Dict` compares
  its keys with `equal`, and the trait `Comparable` is `CustomEqual`.
* `machine_learning` still works, and is now `hidden` and `observation`.
  Programs that import only `action` must import `observation` to use its
  functions.
* `collections.graph` and `collections.pair` were removed.

Other changes that can be noticed:

* A `Dict` is written with its keys and values, and `get` returns a reference.
* Equal vectors have the same hash, whatever memory they reserve.
* `BoundedVector.append` returns whether the element was added.
* An `Int` or a `Byte` that is out of range and a list too long for a
  `BoundedVector` are not read from text.
* `from_int` stops the program if the number is not that of a member of the
  enum.
* `load_file` replaces the string instead of adding to it.
* `Byte`, arrays and vectors are reported as not enumerable, and a `Vector` in
  a state is always reported as ignored by machine learning.
* `BInt` and `LinearlyDistributedInt` can be divided, and a `String` can be
  added to a literal.
* `max`, `min` and `abs` take a `Float` too.
* The loop over a `range` of a negative size ends at once.
* In `python`, calling an empty `PyObject`, or passing one to a call, returns
  false. Literals can be converted, and functions called without arguments.

## Fuzzing, training and interfaces of a game

`rlc game.rl --fuzzer` works without a function `fuzz` in the game. `--fuzz-mode`
says how to play: `legal`, `bytes` or `ui`, and `--fuzz-print` what to print. A
function `check` of the game says what must always be true. See
[Automatic testing](docs/sphinx_doc/language_tour.md#automatic-testing).

These files are gone, since the compiler starts the game by itself:

| Before | Now |
| --- | --- |
| `import learn`, or `$STDLIB/learn.rl` | `--entry=learn` |
| `$STDLIB/ui/pygame_entry.rl --interpret=emit_ui` | `--interpret=pygame` |
| `$STDLIB/ui/canvas_entry.rl --interpret=emit_ui` | `--interpret=canvas` |

The action no longer has to be called `play`: `--action=NAME` names another one, for
`rlc`, `rlc-learn`, `rlc-play`, `rlc-pygame` and the others. In CMake,
`rlc_add_fuzzer`, `rlc_add_pygame` and `rlc` have the same options.

The functions that use `from_random` are compiled only for the actions whose validators
have it. Before, `--entry=learn` compiled them for all of the actions of every game,
which made the library larger and slower to compile.

On macOS `rlc-learn --resume` no longer refuses the network of the same game.

## Interfaces

* `--fuzz-mode=ui`, `show` and `play_ui` check the clicks on squares several times
  faster when the numbers of a position are `LinearlyDistributedInt`.
* An interface can define `needs_no_click` for the actions it leaves without a click on
  purpose, and they are not reported any more.
* `--fuzz-mode=ui` no longer makes the texts of an interface to find their size. The
  window and the web page remember the size of each text, and the window also its picture.
* A `Boxed` around `Unseen` keeps the size of its `Area`, for an empty place that can be
  clicked. Before, it did not show. One around something that is hidden now still hides.
* `Get` reads the elements of a list inside of a `Computed` or a
  `ComputedFor`. Before, the interface that was written did not load.
* The text of an interface says where each widget is and how large, and equal ones
  share a line. `--fuzz-print=tree` prints it for each step of the mode `ui`.
* The fuzz mode `ui` is hundreds of times faster. It also finds buttons that are
  covered or outside of the window, and mistakes in the last screen of a game.
* A widget of your own no longer has an `is_layout` or a `screen.line`. Its `show`
  calls `screen.size` and `screen.describe`.
* `type_name(type(field))` is right inside of `for field of`.
* `Unnamed` shows the fields of a class without their names, as in
  `Game.board -> Unnamed`.
* A variable of several types, such as `Unit | Door`, shows what it holds now,
  with the rule of that type. Before, it was an error. The widget is
  `CurrentValue`. `Nothing` shows nothing.
* A rule for a field is used also when the class around it has no rule and the
  type of the field has no default widget.
* A class with a single field and no rule shows that field without its name. A
  `Game` that only has a `board` does not need `Game -> Field<Game.board>`.
The library of interfaces was rewritten. The interfaces that it generates are
the same, but some names in the rules changed:

| Before | Now |
| --- | --- |
| `map input` | `map argument` |
| `Values` | `OwnValue` |
| `GamePaint.color -> Choice<["red", "blue"]>` in `map input` | `GamePaint.color -> Titles<["red", "blue"]>` in `map value_titles` |
| `Placed<x, y, StackAtPoint, widget>` | `Stacked<Placed<x, y, widget>>` |
| `PlacedAt<at, EveryIndex, widget>` | `EveryIndex<PlacedAt<at, widget>>` |
| `Portrait -> ClickTarget` in `map behaviours` | `fun _is_clickable(Portrait kind)` |
| `Cell<[Face{}, Face{text: "X"}]>` | `Switch<Square<Style{}>, Square<Style{text: "X"}>>` |
| `Style<Sizes{font: 20}, widget>` | `WithSizes<Sizes{font: 20}, widget>` |
| `map button_face` | `map button_content` |
| `Sizes{cell: 40}` | `Sizes{square: 40}` |
| `Sizes{face: "map.ttf"}` | `Sizes{font_name: "map.ttf"}` |
| `Index<"x">` | `for<X> Game.board[X] -> ...` |

`Switch` can hold any widgets, not only squares, and it is an error if their number is
not the number of values that the variable can have. In Python and JavaScript, the
`cell_size` of a theme is `square_size`.

`Tinted` gives a color that a function returns to the widgets inside, which use
it as `tint`. `Glides` moves the elements of a `Scatter`, a `Placed` or a
`PlacedAt` to their new places, instead of showing them there at once. `rgb`
returns a color.

An `Rgb` has a `transparency`, from 0 to 100. The backgrounds of `Boxed` and
`Filled` can change from `color` to `fade`, and have a `shadow`. `WithButtons`
changes the colors, corners, shadow and padding of the buttons inside, and
`Centered` puts the widgets of a `Row` or a `Column` at its middle.

A generated widget no longer gets the name of a class of the runtimes, such as
`Caption`. JavaScript refused to load a module with two of them.

`PassiveWidget` is gone. The modules `ui.python_classes` and
`ui.javascript_classes` are now `ui.interface`, and `ui.scene_theme` is
`ui.theme`.

A widget of your own has one function `emit` for both languages, instead of
two `widget_of`. See
[Your own widget](docs/sphinx_doc/interface-details.md#your-own-widget).
`ui.inspect` is gone.

`--interpret=show` prints an interface as text, `--interpret=play_ui` plays it from
the keyboard. They need neither a compiled game nor a window. `--fuzzer --fuzz-mode=ui`
plays at random and stops when something cannot be clicked. See
[Check it without a window](docs/sphinx_doc/game-interfaces.md#check-it-without-a-window).

A path to a field that does not exist, as `Field<Game.scoer>`, is an error of the
rule that names it. Before, only the generator found it.

## Names that are keywords

Fields, arguments, functions, classes and enum values can have a name that is
a keyword in the language of a wrapper, as `from` in Python. The wrappers and
the interfaces did not work with them. Now the name gets an underscore, as
`from_`, and a `@` in C#. The C headers rename the keywords of C++ too, so a field `new` is
`new_` also in C. See
[Names that are keywords](docs/sphinx_doc/interoperating.md#names-that-are-keywords).

In Ruby, the values of an enum are methods of its class, as
`RLC::Signal.rock`. The wrapper of a program with an enum was not valid
before. Classes start with a capital letter.

## Traits on classes and maps

A class can ask a trait of its template arguments, as in
`cls<Drawable... Kinds> Column`. A wrong argument is an error where it is
written. See [the language reference](docs/sphinx_doc/language-reference.md).

A map can ask a trait of what its rules give, as in
`map to_scene -> Drawable:`.

The functions a trait asks for can be functions of the class. With
`trait<T> Deck: fun draw(T deck) -> Int`, a class with `fun draw() -> Int` is a
`Deck`. `x is Deck` is now true for such a class, where it was false before.

The widgets of interfaces use this. A widget of your own needs two more lines
to go inside the others:

```rlc
fun _is_drawable(HealthBar kind):
    return
```

A parameter of a class can also ask for one class, as in
`cls<Exactly<PathIndex> I, StringLiteral Name> Get`, and a trait can take
values, as in `trait<Language L, T> Emittable`.

## Arithmetic compatibility

Multiplication, division and remainder now group from left to right at the
same precedence. For example, `24 / 6 / 2` evaluates to 2. Through 0.5.1
it evaluated to 8. Write `24 / (6 / 2)` to retain that result. Check mixed
chains in random number calculations, board indexing and scoring before
replaying stored games.

## Functions as arguments

A function that receives another function as an argument can call it. The
compiler crashed before, unless it was assigned to a `ref` first.

A template can call a function that is its template parameter, `F(args)`. See
[function references](docs/value_template_arguments.md#function-references).

## Actions that use other actions

The compiler no longer crashes when an action uses, directly and through
another action, one that is type checked later. It depended on the order of
the actions, and so of the imports: files with actions can now import the
same file, in any order.

* `subaction*` with two frames of the same type is an error. It compiled, but
  the first frame received every action, and the program aborted once it ended.

## Animations

An interface can show something for a moment when an action is made, with the
kind `Animation`, in the window and in the browser. See
[the interface](docs/sphinx_doc/game-interfaces.md#animate-a-move).

## Videos of games

`rlc-pygame game_ui.rl --video game.mp4` writes a game that programs play to a
video, and `--show-clicks` draws the mouse that would make their moves. It needs
the program `ffmpeg`. See [the interface](docs/sphinx_doc/interface-details.md#make-a-video).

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

`ActionFrom<function>` replaces `Callback<function>`. The function now returns
the action that the click makes, instead of applying it to the game. The
interface applies it, so animations and recordings see it. The function must
leave the game as it is, since it is called while drawing too.

`Tooltip` shows a kind beside the mouse while it rests on a widget with
`OnHover`. `WithTooltip<K, Tip>` shows Tip beside the mouse while it rests on
K, without any event.

`Viewport` is a window onto something larger, such as a map. The wheel of the
mouse or two fingers zoom, and dragging moves around. `Scaled<300, K>` shows
K three times as large. `InputBlocking<K>` keeps the mouse from what is behind K,
such as a menu over a board.

New in `ui.scene`: `Wrap`, `PlacedAt`, `ActionSpotsAt`, fonts in `WithSizes`,
and functions that take the viewer, also those of a `ComputedFor`. Seats can be
given to players written in Rulebook, with `--player 1=rl:choose` or `players: { 1: "rl:choose" }`.

The arguments of an action can be classes of numbers: a click, a button and
a target of `ActionSpots` give the numbers inside them in order.
`FirstLegal` puts several clicks on one button of the mouse, and
`EveryIndex` gives the functions of a `Placed` the indices of the enclosing
collections.

`Disc` is a circle with a radius that a function returns and a child at its
center, `Filled` a rectangle, `Framed` shows any kind as a button, and
`Polygon` draws the shape whose corners a function returns.
`Unmarked` hides the marks of what can be clicked. `Sizes` has the `color` of
the texts.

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
