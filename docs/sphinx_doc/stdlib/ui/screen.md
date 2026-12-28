# ui.screen

What one player sees of a game, as text, and what they can click.

`ui.show` fills a `Screen` from the rules of `to_scene`, without a window. In a
program that adds `ui/screen_entry.rl`, `show_ui` prints the first screen and
`play_ui` plays the game from the keyboard.

```rlc
import ui.screen
```

It also imports [`string`](../string.md), [`serialization.print`](../serialization/print.md), [`collections.vector`](../collections/vector.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/screen.rl)

## ClickTarget

```rlc
cls<A> ClickTarget:
    # the part of the game that the widget shows
    String place
    # the file, line and column of the rule that makes it clickable
    String rule
    # 1 for the left button, 3 for the right one, and 0 for the mouse over it
    Int button
    Bool legal
    # what the click does, as text
    String effect
    # the type of the action, or `Select<"unit">`
    String makes
    A action
    # for a `Select`, its name and the value that it selects. Such a click has no
    # action
    String selects
    Int value
```

One thing on the screen that can be clicked. A widget that takes both buttons
of the mouse has two. `A` is a type that holds any action of the game, as
`AnyGameAction`.

In tic-tac-toe, the second square of the board has the `place`
`Game.board.slots[0][1]` and the `action` `GameMark {x: 1, y: 0}`. When it has a
mark already, `legal` is false.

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
    String field
    Int number
```

A field of an element of a list, for `Get`.

## GivenNumber

```rlc
cls GivenNumber:
    Bool known
    Bool own
    Int number
```

A number that a rule gives now. It is not `known` when nothing is selected, for
example. It is `own` for `OwnValue`, which stands for each value of an argument.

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
    # a line for each widget, with what is inside of it below
    String text
    Vector<ClickTarget<A>> targets
    Vector<Selection> selections
    # how many lines there are, and the last one without its place and its end
    Int lines
    String last_place
    String last_content
    String last_rule
    # Whether only the targets are needed, without any text. It is faster.
    Bool silent
    Vector<ShortName> names
    # The rest is where `show` is now: the elements around the widget, with
    # their positions and their fields, the outermost first.
    Vector<Int> indices
    Vector<Vector<ElementNumber>> elements
    Int depth
    # what the next line starts with: the part of the game, and the widgets
    # around the one that it is about
    String label
    String around
    # what it ends with
    String note
    # the part of the game that is being shown, and the rule that says how
    String place
    String rule
    # whether the next line is the first of its rule
    Bool rule_starts
    # the rules of simulation_events that wait for a widget
    Vector<String> event_rules
    # whether it is beside the mouse, where nothing can be clicked
    Bool beside
    Bool every_index
    Bool is_over
```

The interface as the player `viewer` sees it. -1 is somebody who only sees what
everyone knows, and -2 sees everything.

### Methods of Screen

```rlc
fun init()
```

```rlc
fun clear()
```

Forgets what is shown, and keeps the viewer and what is selected.

```rlc
fun start_line()
```

Forgets what the next line starts and ends with.

```rlc
fun add_label(String step)
```

Writes the place that the next line is about: slots, or \[0\].captain when both
are on the same line.

```rlc
fun line(String content)
```

Writes a line for a widget.

```rlc
fun write_around(String content)
```

Writes a widget before the one inside of it, on the same line.

```rlc
fun add_note(String content)
```

Adds to the end of the next line.

```rlc
fun find_name(String full) -> Int
```

The position in `names` of a text, or -1.

```rlc
fun keep_name(String full, String short) -> String
```

Keeps a short text for a long one.

```rlc
fun find_selection(String name) -> Int
```

The position in `selections` of a name, or -1.

```rlc
fun selected(String name) -> GivenNumber
```

What is selected under a name. It is not known when nothing is.

```rlc
fun select(String name, Int value)
```

Selects a value.

```rlc
fun click_selection(ClickTarget<A> target)
```

Does what a target that selects does. A click on what is selected already
forgets it. The mouse over a widget does not.

```rlc
fun forget_after(Int text_size, Int targets_size)
```

Forgets the text and the targets after some point, for a widget that shows
nothing.

## EqualItems

```rlc
cls EqualItems:
    String content
    String rule
    Int first
    Int last
    # where the text and the targets of the first one start
    Int text_start
    Int targets_start
```

Elements of a list that are one after the other and look the same, where nothing
is legal. They take a single line:

**Example:**

```rl
[0..12]: Switch > Square gray    targets 0..12 (not legal)
```

### Methods of EqualItems

```rlc
fun init()
```

```rlc
fun<A> add(Screen<A> screen, Int position, Int lines, Int text_start, Int targets_start)
```

Looks at the element that was just written at a position, and removes its
line when it is as those before.

```rlc
fun<A> finish(Screen<A> screen, Int targets_end)
```

Writes again the line of the elements, if they are more than one.
`targets_end` is where their targets end.

## Functions

```rlc
fun known_number(Int number) -> GivenNumber
```

Returns a number that is known.
