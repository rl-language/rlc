# ui.screen

What one player sees of a game, and what they can click.

`ui.show` fills a `Screen` from the rules of `to_scene`, without a window. `rlc
--interpret=show` prints the first screen of a game, and `--interpret=play_ui` plays
it from the keyboard. The fuzz mode `ui` clicks on it.

```rlc
import ui.screen
```

It also imports [`string`](../string.md), [`serialization.print`](../serialization/print.md), [`collections.vector`](../collections/vector.md), [`ui.screen_layout`](../ui/screen_layout.md), [`ui.values`](../ui/values.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/screen.rl)

## Constants

```rlc
const MAX_NUMBERS = 16
```

## ClickTarget

```rlc
cls<A> ClickTarget:
    # the widget, by its position in the `boxes` of the screen
    Int box
    # 1 for the left button, 3 for the right one, and 0 for the mouse over it
    Int button
    Bool legal
    # the name of the type of the action, or `Select<"unit">`
    StringLiteral makes
    A action
    # Whether it is a `Select`, with its name and the value that it selects. Such a
    # click has no action.
    Bool is_select
    StringLiteral selects
    Int value
```

One thing on the screen that can be clicked. A widget that takes both buttons
of the mouse has two. `A` is a type that holds any action of the game, as
`AnyGameAction`.

In tic-tac-toe, the second square of the board has the `action` `GameMark {x: 1, y:
0}`. When it has a mark already, `legal` is false.

### Methods of ClickTarget

```rlc
fun plays() -> Bool
```

Whether a click plays an action, and does not only select.

## Selection

```rlc
cls Selection:
    String name
    Int value
```

What is selected under a name, with a `Select`.

## ElementNumber

```rlc
cls ElementNumber:
    Int depth
    StringLiteral field
    Int number
```

A field of an element of a list, for `Get`. `depth` says which of the lists around
the widget has the element, from the outermost.

## GivenNumber

```rlc
cls GivenNumber:
    Bool known
    Bool own
    Int number
```

A number that a rule gives now. It is not `known` when nothing is selected, for
example. It is `own` for `OwnValue`, which stands for each value of an argument.

## ActionNumbers

```rlc
cls ActionNumbers:
    Int[MAX_NUMBERS] values
    Int count
```

The numbers in an action, or those given to a function. They are at most
`MAX_NUMBERS`.

### Methods of ActionNumbers

```rlc
fun append(Int number)
fun size() -> Int
fun get(Int position) -> Int
```

## ClickAfterSelecting

```rlc
cls ClickAfterSelecting:
    # the widget, or -1 for those that are there only when it is legal
    Int box
    Int button
    StringLiteral makes
    ActionNumbers numbers
    # the numbers that are what is selected under `selection`, and those that can be any
    Bool[MAX_NUMBERS] are_selected
    Bool[MAX_NUMBERS] can_be_any
    StringLiteral selection
```

A click that plays an action with what is selected. With a unit selected it plays one
action, and with another unit another. It is kept so that nothing has to be selected
to know them.

## ScreenMark

```rlc
cls ScreenMark:
    Int targets
    Int after_selecting
```

Where the lists of a `Screen` ended, to forget what comes after.

## BoxText

```rlc
cls BoxText:
    # the widget, or nothing for one that has no line of its own
    String title
    # the part of the game that it shows, after the one around it
    String label
    # the file, line and column of the rule that says how, if this is its first box
    String rule
    # whether those inside have lines of their own, even when there is only one
    Bool lists
```

A line of the text of the screen, which belongs to the box at the same position.

## ShortName

```rlc
cls ShortName:
    String full
    String short
```

A text that takes long to write, kept by the name that it was written from.

## Screen

```rlc
cls<A> Screen:
    Int viewer
    Vector<Selection> selections
    # the widgets, and what can be clicked
    ScreenLayout boxes
    Vector<ClickTarget<A>> targets
    # What to find. Whoever only plays the game needs neither the texts nor what is
    # not legal, and it is much faster without them.
    Bool described
    Bool only_legal
    # Which types of action the game waits for, by their positions in `A`, or nothing when
    # that is not known. With `only_legal`, the clicks for the others are not looked at.
    Vector<Bool> waited
    # whether to keep what could be played after selecting something else
    Bool finds_after_selecting
    Vector<ClickAfterSelecting> after_selecting
    # Whether something else changes with the selection, so that only showing the game
    # again tells what.
    Bool depends_on_selection
    # whether a value asked what is selected
    Bool reads_selection
    # the texts, when `described`
    Vector<BoxText> words
    Vector<String> effects
    Vector<String> target_rules
    Vector<ShortName> names
    # The rest is where `show` is now: the elements around the widget, with
    # their positions and their fields, the outermost first.
    Vector<Int> indices
    Vector<ElementNumber> elements
    # what the next box starts with
    BoxText next
    # the rule for the part of the game that is being shown
    String rule
    # the rules of simulation_events that wait for a widget
    Vector<String> event_rules
    # whether it is beside the mouse, where nothing can be clicked
    Bool beside
    # what an `EveryIndex` and a `Stacked` tell to the widget inside
    Bool every_index
    Bool stacked
    Bool is_over
```

The interface as the player `viewer` sees it. -1 is somebody who only sees what
everyone knows, and -2 sees everything.

### Methods of Screen

```rlc
fun init()
```

```rlc
fun wait_for(Vector<A> moves)
```

Says that the game waits for the types of some actions, and for no other.

```rlc
fun<M> can_skip(M action) -> Bool
```

Whether a click that plays an action can be skipped, since the game waits for others.

```rlc
fun clear()
```

Forgets what is shown, and keeps the viewer and what is selected.

```rlc
fun start_words()
```

```rlc
fun open_box() -> Int
```

Opens the box of a widget, and returns its position. `next` says which part of the
game it is about.

```rlc
fun close_box(Int position, Int around, Bool shown, ScreenMark before)
```

Closes a box, or forgets it with all that is inside of it when it is not shown.

```rlc
fun forget_targets(Int count)
```

Keeps only the first targets.

```rlc
fun mark() -> ScreenMark
```

```rlc
fun describe(String title)
```

Says what the current widget is, in the text of the screen.

```rlc
fun list_children()
```

Gives the current widget lines below it, one for each of those inside of it.

```rlc
fun size(Int width, Int height)
```

Gives a size to the current widget, in pixels.

```rlc
fun find_name(String full) -> Int
```

The position in `names` of a text, or -1.

```rlc
fun keep_name(String full, String short) -> String
```

Keeps a short text for a long one.

```rlc
fun find_selection(StringLiteral name) -> Int
```

The position in `selections` of a name, or -1.

```rlc
fun selected(StringLiteral name) -> GivenNumber
```

What is selected under a name. It is not known when nothing is.

```rlc
fun select(StringLiteral name, Int value)
```

Selects a value.

```rlc
fun click_selection(ClickTarget<A> target)
```

Does what a target that selects does. A click on what is selected already
forgets it. The mouse over a widget does not.

```rlc
fun can_be_clicked(Int position) -> Bool
```

Whether a player can click a target: it is legal, some of it is in the window, and
nothing takes its clicks. The topmost legal target under the mouse takes the
click, so that a unit does not hide its square.

```rlc
fun is_reachable(Int box, Int button, Int next) -> Bool
```

As above, for a click with a button on some box. `next` is the first target that
is over it.

```rlc
fun text() -> String
```

The whole screen as text. It is empty unless the screen is `described`.

```rlc
fun write_boxes(ScreenWriter writer, Int position, Int depth)
```

Writes a box, and those inside of it below. A box with a single one inside has it
on the same line.

```rlc
fun write_inside(ScreenWriter writer, Int position, Int depth)
```

```rlc
fun is_silent(Int position) -> Bool
```

Whether a box has nothing to say, as the text before a `Titled`.

```rlc
fun has_lines(Int position) -> Bool
```

```rlc
fun only_child(Int position) -> Int
```

Returns the only box inside of one, or -1 when they are more or have their own lines.

```rlc
fun first_target_of(Int box) -> Int
```

The position of the first target of a box, or of those after it. The targets are
in the order of their boxes.

```rlc
fun fill_line(ScreenWriter writer, ScreenLine line, Int position) -> Int
```

Fills the line that starts with a box, and returns the last box in it.

## ScreenLine

```rlc
cls ScreenLine:
    String label
    # the widgets, also with where their boxes are
    String widgets
    String content
    String targets
    String rule
    # the first and the last target
    Int first_target
    Int last_target
    Bool has_legal
    Int number
    # the box that is not written yet
    Int x
    Int y
    Int width
    Int height
    # where the box of the whole line is
    ScreenBox box
```

A line of the text of a screen, which can be about several boxes.

### Methods of ScreenLine

```rlc
fun start(ScreenBox box)
fun add(BoxText words, ScreenBox box)
```

```rlc
fun place() -> String
```

8,40.

```rlc
fun box_size() -> String
```

64x64.

```rlc
fun add_target(Int number, Int button, Bool legal, String effect, String rule)
```

## ScreenWriter

```rlc
cls ScreenWriter:
    String text
    String last_rule
    String last_target_rule
```

Writes the lines of a screen. A rule is not written again when it is that of the line
before.

### Methods of ScreenWriter

```rlc
fun new_rule(String rule) -> String
```

Returns the rule of a click, or nothing when it is that of the click before.

```rlc
fun write(ScreenLine line, Int depth)
fun write_line(
    Int depth,
    String label,
    String content,
    String place,
    String targets,
    String rule
)
```

## EqualLines

```rlc
cls EqualLines:
    ScreenLine first
    ScreenLine last
    Int count
```

Elements of a list that are one after the other and look the same, where nothing
is legal. They take a single line:

**Example:**

```rl
[0..12]: Switch > Square gray  8,8 to 844,8, each 64x64    targets 0..12 (not legal)
```

A mark breaks a run of identical cells in the screen description.

| Before | After |
| --- | --- |
| ![EqualLines before](../../imgs/ui/reference/EqualLines_before.png) | ![EqualLines after](../../imgs/ui/reference/EqualLines_after.png) |

### Methods of EqualLines

```rlc
fun can_add(ScreenLine line) -> Bool
```

Whether a line comes after the others and says the same.

```rlc
fun add(ScreenLine line)
fun write(ScreenWriter writer, Int depth)
```

## Functions

```rlc
fun known_number(Int number) -> GivenNumber
```

Returns a number that is known.

```rlc
fun<A> count_types(A any) -> Int
```

How many types a value can hold, as `A | B` holds two.

```rlc
fun<A, M> position_in(A any, M action) -> Int
```

The position of the type of `action` among those that `any` can hold, or -1.

```rlc
fun<A> held_position(A any) -> Int
```

The position of the type that a value holds now.
