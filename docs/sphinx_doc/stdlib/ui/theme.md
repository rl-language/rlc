# ui.theme

Colors, sizes and fonts. `ui.scene` imports this.

```rlc
import ui.theme
```

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/theme.rl)

## Colors

### Palette

```rlc
enum Palette:
    none
    red
    green
    blue
    yellow
    orange
    purple
    black
    white
    gray
    tint
```

The colors that have a name. `none` is the usual color of the interface, and
`tint` is the color that the `Tinted` around a widget gives.

**Satisfies:** [`BoundedInBytes`](../serialization/to_byte_vector.md#boundedinbytes), [`ByteVectorParsable`](../serialization/to_byte_vector.md#bytevectorparsable), [`ByteVectorSerializable`](../serialization/to_byte_vector.md#bytevectorserializable), [`Enum`](../enum_utils.md#enum), [`Enumerable`](../enumeration.md#enumerable), [`StringParsable`](../string.md#stringparsable), [`StringSerializable`](../string.md#stringserializable).

### Rgb

```rlc
cls Rgb:
    Int r
    Int g
    Int b
    Int transparency
```

Any other color, as its amounts of red, green and blue, from 0 to 255.

**Example:**

```rl
map to_scene:
    Game -> Filled<Rectangle{width: 90, height: 40, color: Rgb{r: 47, g: 56, b: 73}}>
```

`transparency` is how much you see of what is behind, from 0 for nothing to 100
for everything.

### Color

```rlc
using Color = Palette | Rgb
```

A color: a name such as `red`, or an `Rgb`.

### Functions

```rlc
fun rgb(Int r, Int g, Int b) -> Rgb
```

Returns a color, for a function that gives one to a `Tinted`.

**Example:**

```rl
fun owner_color(Unit unit) -> Rgb:
    if unit.owner == 0:
        return rgb(52, 112, 205)
    return rgb(190, 62, 70)
```

```rlc
fun rgb(Int r, Int g, Int b, Int transparency) -> Rgb
```

The same, for a color that lets you see what is behind.

## Sizes

### Inherit

```rlc
enum Inherit:
    theme
```

What a size is when you do not write it: the usual one.

**Satisfies:** [`BoundedInBytes`](../serialization/to_byte_vector.md#boundedinbytes), [`ByteVectorParsable`](../serialization/to_byte_vector.md#bytevectorparsable), [`ByteVectorSerializable`](../serialization/to_byte_vector.md#bytevectorserializable), [`Enum`](../enum_utils.md#enum), [`Enumerable`](../enumeration.md#enumerable), [`StringParsable`](../string.md#stringparsable), [`StringSerializable`](../string.md#stringserializable).

### Size

```rlc
using Size = Inherit | Int
```

A size in pixels, or the usual one.

### Weight

```rlc
enum Weight:
    theme
    regular
    bold
```

How thick a text is. `theme` is the usual thickness.

**Satisfies:** [`BoundedInBytes`](../serialization/to_byte_vector.md#boundedinbytes), [`ByteVectorParsable`](../serialization/to_byte_vector.md#bytevectorparsable), [`ByteVectorSerializable`](../serialization/to_byte_vector.md#bytevectorserializable), [`Enum`](../enum_utils.md#enum), [`Enumerable`](../enumeration.md#enumerable), [`StringParsable`](../string.md#stringparsable), [`StringSerializable`](../string.md#stringserializable).

### Sizes

```rlc
cls Sizes:
    # the side of a `Square`
    Size square
    # the height of a text
    Size font
    # the space between widgets
    Size gap
    # The font: a file in the folder of the pictures, or names of fonts of the
    # computer, as "Georgia, serif". The first one found is used.
    StringLiteral font_name
    Weight weight
    # the color of the texts
    Color color
```

The sizes, the font and the text color of a `WithSizes`. What you leave out does not
change.

**Example:**

```rl
map to_scene:
    Game -> WithSizes<Sizes{font: 32, font_name: "fonts/map.ttf"}, Field<Game.score>>
```

### Buttons

```rlc
cls Buttons:
    Color color
    # the color at the bottom, for a button that changes slowly from `color`
    # at the top to this one
    Color fade
    # how round the corners are
    Size radius
    # how many pixels the shadow reaches around the button
    Size shadow
    # the space between the border and what is inside
    Size padding
```

How the buttons in a `WithButtons` look. What you leave out does not change.

**Example:**

```rl
map to_scene:
    Game -> WithButtons<Buttons{color: orange, radius: 12, shadow: 6}, Button<"Wait", OnClick<GameWait>>>
```

## Themes

### Colors

```rlc
cls Colors:
    # behind everything
    Color background
    Color text
    # the background of buttons, and of squares without a color
    Color button
    # the border of what you can click
    Color active
    # the border of what you can click with the right button
    Color secondary
    # the border of what is under the mouse
    Color hover
    # the border of what is selected
    Color selected
```

The colors of the whole interface. What you leave out keeps its usual color.

### Theme

```rlc
cls<Colors C> Theme:
    Colors colors
```

What a rule of `to_theme` gives: the colors of a game.

#### Methods of Theme

```rlc
fun init()
```

### to_theme

```rlc
map to_theme -> Exactly<Theme>:
    for<T> T -> Theme<Colors{}>
```

The colors of a game.

**Example:**

```rl
map to_theme:
    Game -> Theme<Colors{background: black, text: white}>
```
