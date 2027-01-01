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

Change the named color from red to blue.

| Before | After |
| --- | --- |
| ![Palette before](../../imgs/ui/reference/Palette_before.png) | ![Palette after](../../imgs/ui/reference/Palette_after.png) |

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

Replace green with a custom slate color.

| Before | After |
| --- | --- |
| ![Rgb before](../../imgs/ui/reference/Rgb_before.png) | ![Rgb after](../../imgs/ui/reference/Rgb_after.png) |

`transparency` is how much you see of what is behind, from 0 for nothing to 100
for everything.

### Color

```rlc
using Color = Palette | Rgb
```

A color: a name such as `red`, or an `Rgb`.

Replace green with a custom slate color.

| Before | After |
| --- | --- |
| ![Color before](../../imgs/ui/reference/Color_before.png) | ![Color after](../../imgs/ui/reference/Color_after.png) |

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

Tint the symbol and number by owner.

| Before | After |
| --- | --- |
| ![rgb before](../../imgs/ui/reference/rgb_function_before.png) | ![rgb after](../../imgs/ui/reference/rgb_function_after.png) |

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

Change the color and inherit the outer font size.

| Before | After |
| --- | --- |
| ![Inherit before](../../imgs/ui/reference/Inherit_before.png) | ![Inherit after](../../imgs/ui/reference/Inherit_after.png) |

**Satisfies:** [`BoundedInBytes`](../serialization/to_byte_vector.md#boundedinbytes), [`ByteVectorParsable`](../serialization/to_byte_vector.md#bytevectorparsable), [`ByteVectorSerializable`](../serialization/to_byte_vector.md#bytevectorserializable), [`Enum`](../enum_utils.md#enum), [`Enumerable`](../enumeration.md#enumerable), [`StringParsable`](../string.md#stringparsable), [`StringSerializable`](../string.md#stringserializable).

### Size

```rlc
using Size = Inherit | Int
```

A size in pixels, or the usual one.

Increase the font size while using the default font.

| Before | After |
| --- | --- |
| ![Size before](../../imgs/ui/reference/Size_before.png) | ![Size after](../../imgs/ui/reference/Size_after.png) |

### Weight

```rlc
enum Weight:
    theme
    regular
    bold
```

How thick a text is. `theme` is the usual thickness.

Enlarge the score and make it bold.

| Before | After |
| --- | --- |
| ![Weight before](../../imgs/ui/reference/Weight_before.png) | ![Weight after](../../imgs/ui/reference/Weight_after.png) |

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

Increase the font size while using the default font.

| Before | After |
| --- | --- |
| ![Sizes before](../../imgs/ui/reference/Sizes_before.png) | ![Sizes after](../../imgs/ui/reference/Sizes_after.png) |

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

Round the corners and add a shadow.

| Before | After |
| --- | --- |
| ![Buttons before](../../imgs/ui/reference/Buttons_before.png) | ![Buttons after](../../imgs/ui/reference/Buttons_after.png) |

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

Switch the game to light text on a dark background.

| Before | After |
| --- | --- |
| ![Colors before](../../imgs/ui/reference/Colors_before.png) | ![Colors after](../../imgs/ui/reference/Colors_after.png) |

### Theme

```rlc
cls<Colors C> Theme:
    Colors colors
```

What a rule of `to_theme` gives: the colors of a game.

Switch the game to light text on a dark background.

| Before | After |
| --- | --- |
| ![Theme before](../../imgs/ui/reference/Theme_before.png) | ![Theme after](../../imgs/ui/reference/Theme_after.png) |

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

Switch the game to light text on a dark background.

| Before | After |
| --- | --- |
| ![to_theme before](../../imgs/ui/reference/to_theme_before.png) | ![to_theme after](../../imgs/ui/reference/to_theme_after.png) |
