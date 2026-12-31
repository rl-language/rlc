# ui.screen_layout

Where everything on the screen goes. `ui.show` makes a `ScreenBox` for each widget, and the
functions here give it a size and a place.

It takes two walks. In the first, each widget opens a box, then those inside of it
open theirs, and when they are done the outer one knows its size. The second is
`place_all`: it goes from the outermost box to the innermost, and turns the places
inside of each box into places in the window.

All of this only needs numbers. It opens no window, so it runs also in the fuzzer.

```rlc
import ui.screen_layout
```

It also imports [`collections.vector`](../collections/vector.md), [`math.numeric`](../math/numeric.md), [`string`](../string.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/screen_layout.rl)

## ScreenBox

```rlc
cls ScreenBox:
    Int x
    Int y
    Int width
    Int height
    # the position in the list after the last box inside of this one
    Int end
    # for an element of a list, its position there, otherwise -1
    Int number
    # whether those inside go in the middle, also when the box gets larger
    Bool centers
    # 0 when the boxes inside are side by side, 1 when one is under the other, and
    # otherwise -1
    Int axis
    # whether a `Wrap` around it can continue its boxes on the next line
    Bool flows
    # whether it only holds the box inside of it, as for a `Field`
    Bool is_field
    # how large the boxes inside are drawn, in percent. It is 0 when they are as large
    # as they say, and -1 in a `Viewport`, where the player chooses
    Int percent
    # the `Scaled` or the `Viewport` that it is in, by its position in the list, or
    # -1. Its place is counted in the pixels of that one
    Int frame
    # whether `lay_at_pixels` moved it already
    Bool placed
    # whether it is beside the mouse. It is not at its place, and cannot be clicked
    Bool beside
```

The rectangle of a widget. Its position is counted from the box around it until
`place_all`, and then from the top left of the window.

## WidgetSizes

```rlc
cls WidgetSizes:
    # the side of a `Square`
    Int square
    Int font
    # the space between widgets
    Int gap
    # the space around the text of a button
    Int padding
```

The sizes that the widgets use, which `WithSizes` and `WithButtons` change.

### Methods of WidgetSizes

```rlc
fun init()
```

### Functions on WidgetSizes

```rlc
fun text_width(WidgetSizes look, Int characters) -> Int
```

How wide and high a text is. Without a window there is no font to measure, so each
character counts as much as one of usual size.

```rlc
fun text_height(WidgetSizes look) -> Int
```

## ScreenLayout

```rlc
cls ScreenLayout:
    Vector<ScreenBox> list
    WidgetSizes look
    # the box that is being made
    Int current
    # whether some box is beside the mouse
    Bool has_beside
    # the boxes with nothing behind them that can be clicked, as `InputBlocking`
    Vector<Int> blockers
```

The boxes of a screen, each before those inside of it.

### Methods of ScreenLayout

```rlc
fun init()
fun clear()
```

```rlc
fun open() -> Int
```

Opens a box in the current one, and returns its position.

```rlc
fun put_beside()
```

Says that the current box is beside the mouse.

```rlc
fun close(Int position, Int around)
```

Finishes a box. The current one is then `around`.

```rlc
fun forget(Int position, Int around)
```

Forgets a box and those inside of it, since it shows nothing.

```rlc
fun at(Int position) -> ref ScreenBox
```

The box at a position, which must be in the list. There is no check, since these
functions look at every box of the screen several times.

```rlc
fun now() -> ref ScreenBox
```

The current box. Do not keep it while others are opened.

```rlc
fun size(Int width, Int height)
```

Gives a size to the current box.

```rlc
fun size_text(Int characters)
```

Gives the size of a text on one line to the current box. It takes the number of
characters, since most screens are made without anyone who reads the text.

```rlc
fun add_text(String text)
```

Opens a box with a text, and closes it.

```rlc
fun next_inside(Int position) -> Int
```

Returns a box that is directly inside of the current one, or the next one that takes
room if it is beside the mouse. It is the size of the list when there is none.

```rlc
fun lay_over()
```

Puts the boxes inside of the current one on top of each other, and makes it as
large as the largest of them.

```rlc
fun lay_in_line(Int axis)
```

Puts them one after the other: side by side when `axis` is 0, and one under
the other when it is 1.

```rlc
fun center_line()
```

Moves the boxes of a line to the middle of its other side.

```rlc
fun lay_in_grid(Int columns, Int count)
```

Puts them in rows of `columns`, by their numbers, where all of them are as large
as the largest. `count` is how many there would be if all of them showed.

```rlc
fun lay_in_lines(Int limit)
```

Puts them side by side in lines that are at most `limit` pixels wide. What is in
a list, or in a row of buttons, continues on the next line too.

```rlc
fun inside_fields(Int position) -> Int
```

The box that a `Field` holds, or the one at `position` when that is not a `Field`.

```rlc
fun lay_on_squares(Int side, Int pitch)
```

Puts them on squares of a board: the x and y of each one are its column and its
row, and `pitch` is how far the squares are from each other.

```rlc
fun lay_at_pixels(Bool stacked)
```

Puts them around pixels: the x and y of each one are where its middle goes. Those
at the same pixel go side by side, unless they are `stacked`.

```rlc
fun lay_at_pixel(Int first, Int x, Int y)
```

Puts a box and those after it that are at the same pixel side by side.

```rlc
fun pad(Int padding, Int least_width, Int least_height)
```

Makes the current box larger than what is inside of it.

```rlc
fun has_children() -> Bool
```

Whether some box is directly inside of the current one.

```rlc
fun place_all(Int margin)
```

The second walk: turns the places inside of the boxes into places in the window,
where the outermost box is `margin` pixels from the corner.

```rlc
fun is_in_window(Int position) -> Bool
```

Whether some of a box is in the window. What is in a `Viewport` or in a `Scaled`
counts as if it was, since the player can move there.

```rlc
fun covers(Int above, Int below) -> Bool
```

Whether one box hides all of another.

## LineOfBoxes

```rlc
cls LineOfBoxes:
    Int gap
    Int limit
    Int x
    Int y
    Int height
    Int widest
```

The lines of a `Wrap`, while boxes are added to them.

### Methods of LineOfBoxes

```rlc
fun add(ScreenBox box)
```

Puts a box after the others, or in the next line if there is no room.

## Functions

```rlc
fun starts_character(Byte c) -> Bool
```

Whether a byte starts a character. Those that take several bytes count once.

```rlc
fun character_count(String text) -> Int
fun character_count(StringLiteral text) -> Int
```
