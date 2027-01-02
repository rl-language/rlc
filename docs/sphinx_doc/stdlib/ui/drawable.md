# ui.drawable

What you can draw: texts, boards, pictures, buttons and animations. These are
the widgets that you write in the rules of `to_scene`. `ui.scene` imports this.

```rlc
import ui.drawable
```

It also imports [`string`](../string.md), [`bounded_arg`](../bounded_arg.md), [`collections.vector`](../collections/vector.md), [`hidden`](../hidden.md), [`none`](../none.md), [`ui.theme`](../ui/theme.md), [`ui.event`](../ui/event.md), [`ui.ui_value`](../ui/ui_value.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/drawable.rl)

## Drawable

```rlc
trait<T> Drawable:
    fun _is_drawable(T kind)
```

Everything that can be drawn: `Label`, `Column`, `Button` and the others on
this page. We call them widgets. A widget of your own needs this function
before you can put it inside of another widget. It does nothing.

**Example:**

```rl
cls HealthBar:
    Bool unused

fun _is_drawable(HealthBar kind):
    return
```

Example output for a custom health display, built here with boxed labels.

| Before | After |
| --- | --- |
| ![Drawable before](../../imgs/ui/reference/Drawable_before.png) | ![Drawable after](../../imgs/ui/reference/Drawable_after.png) |

**Satisfied by:** [`ActionButtons`](#actionbuttons), [`ActionSpots`](#actionspots), [`ActionSpotsAt`](#actionspotsat), [`ActionTitle`](#actiontitle), [`Animation`](#animation), [`Boxed`](#boxed), [`Button`](#button), [`Caption`](#caption), [`Centered`](#centered), [`Column`](#column), [`Computed`](#computed), [`ComputedFor`](#computedfor), [`CurrentValue`](#currentvalue), [`Delayed`](#delayed), [`Disc`](#disc), [`EnumLabel`](#enumlabel), [`EveryIndex`](#everyindex), [`Expands`](#expands), [`Field`](#field), [`Fields`](#fields), [`Filled`](#filled), [`Follows`](#follows), [`Framed`](#framed), [`Glides`](#glides), [`Grid`](#grid), [`Grid2D`](#grid2d), [`InputBlocking`](#inputblocking), [`Label`](#label), [`Lasts`](#lasts), [`Layers`](#layers), [`LegalButtons`](#legalbuttons), [`List`](#list), [`NamedFields`](#namedfields), [`OwnerOnly`](#owneronly), [`Paragraph`](#paragraph), [`Picture`](#picture), [`PictureOf`](#pictureof), [`Placed`](#placed), [`PlacedAt`](#placedat), [`Polygon`](#polygon), [`Ring`](#ring), [`Rises`](#rises), [`Row`](#row), [`Scaled`](#scaled), [`Scatter`](#scatter), [`Square`](#square), [`Stacked`](#stacked), [`Switch`](#switch), [`Tinted`](#tinted), [`Titled`](#titled), [`Tooltip`](#tooltip), [`Travels`](#travels), [`Unmarked`](#unmarked), [`Unnamed`](#unnamed), [`Unseen`](#unseen), [`Viewport`](#viewport), [`When`](#when), [`WithButtons`](#withbuttons), [`WithEvents`](#withevents), [`WithSizes`](#withsizes), [`WithTooltip`](#withtooltip), [`Wrap`](#wrap).

## Clickable

```rlc
trait<T> Clickable:
    fun _is_clickable(T kind)
```

A widget that can take the clicks of a rule of `simulation_events`, such as
`Square` and `Button`. If the part of the game in the rule is drawn by several
widgets, one inside of the other, the first of these takes the click.

`Row`, `Label` and most of the others do not take clicks. Write this function
to let one of them do it:

**Example:**

```rl
using Score = Label<Text{prefix: "Score "}>

fun _is_clickable(Score kind):
    return
```

A score label becomes an available click.

| Before | After |
| --- | --- |
| ![Clickable before](../../imgs/ui/reference/Clickable_before.png) | ![Clickable after](../../imgs/ui/reference/Clickable_after.png) |

**Satisfied by:** [`Button`](#button), [`CurrentValue`](#currentvalue), [`Disc`](#disc), [`Filled`](#filled), [`Framed`](#framed), [`PictureOf`](#pictureof), [`Ring`](#ring), [`Square`](#square), [`Switch`](#switch).

## CanShowEmptyText

```rlc
trait<T> CanShowEmptyText:
    fun shows_empty_text(T widget) -> Bool
```

A widget T that can show a text that is empty. That has no width, so nobody can
click it.

**Satisfied by:** [`Caption`](#caption), [`Switch`](#switch), [`WithEvents`](#withevents), [`WithSizes`](#withsizes).

## Functions

```rlc
fun<K> any_shows_empty_text(K widget) -> Bool
```

Whether a widget in the fields of `widget` can show an empty text.

## Showing one variable

Each of these draws one variable of the game. The rule says which one: in
`Game.turn -> Label<Text{}>`, it is `turn`. In `Field<Game.turn, Label<Text{}>>`,
it is `turn` too.

### Text

```rlc
cls Text:
    StringLiteral prefix
    StringLiteral suffix
```

The text of a `Label`. `prefix` is written before the variable, and `suffix`
after it. In the example, when `turn` is 3 you see "Turn 3 of 10".

To show the result of a method, use
`Computed<Board::current_player, Label<Text{prefix: "Player "}>>`.

**Example:**

```rl
map to_scene:
    Game.turn -> Label<Text{prefix: "Turn ", suffix: " of 10"}>
```

Give the turn number a prefix and suffix.

| Before | After |
| --- | --- |
| ![Text before](../../imgs/ui/reference/Text_before.png) | ![Text after](../../imgs/ui/reference/Text_after.png) |

### Label

```rlc
cls<Text T> Label
```

Writes a variable of the game as text. In the example, you see "Turn 3" and
under it "2 units".

**Example:**

```rl
map to_scene:
    Game -> Column<
        Field<Game.turn, Label<Text{prefix: "Turn "}>>,
        Computed<unit_count, Label<Text{suffix: " units"}>>
    >
```

Label both numbers.

| Before | After |
| --- | --- |
| ![Label before](../../imgs/ui/reference/Label_before.png) | ![Label after](../../imgs/ui/reference/Label_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`Unclickable`](../ui/show.md#unclickable).

### Paragraph

```rlc
cls<Int Width> Paragraph
```

Writes a text on several lines. A new line starts after `Width` pixels.

**Example:**

```rl
map to_scene:
    Game -> Field<Game.story, Paragraph<220>>
```

Wrap the story at 220 pixels.

| Before | After |
| --- | --- |
| ![Paragraph before](../../imgs/ui/reference/Paragraph_before.png) | ![Paragraph after](../../imgs/ui/reference/Paragraph_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`Unclickable`](../ui/show.md#unclickable).

### EnumLabel

```rlc
cls EnumLabel
```

Writes a variable whose type is an enum, by its name. In the example, when
`color` is `Color::red` you see "red".

**Example:**

```rl
map to_scene:
    Game -> Field<Game.color, EnumLabel>
```

Show the name of the second color.

| Before | After |
| --- | --- |
| ![EnumLabel before](../../imgs/ui/reference/EnumLabel_before.png) | ![EnumLabel after](../../imgs/ui/reference/EnumLabel_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`Unclickable`](../ui/show.md#unclickable).

### Style

```rlc
cls Style:
    StringLiteral text
    Color color
```

The text and the background color of a `Square`. Leave out what you do not
need: `Style{}` is an empty square with the usual color.

**Example:**

```rl
map to_scene:
    Game -> Row<Square<Style{text: "X", color: red}>, Field<Game.turn>>
```

Give the empty square a red background and an X.

| Before | After |
| --- | --- |
| ![Style before](../../imgs/ui/reference/Style_before.png) | ![Style after](../../imgs/ui/reference/Style_after.png) |

### Square

```rlc
cls<Style S> Square
```

Draws a colored square with a text in the middle. It is always the same, and
shows no variable of the game. In a `Switch`, a variable chooses which square
you see.

**Example:**

```rl
map to_scene:
    Game -> Row<Square<Style{text: "X", color: red}>, Field<Game.turn>>
```

Add a square beside the turn.

| Before | After |
| --- | --- |
| ![Square before](../../imgs/ui/reference/Square_before.png) | ![Square after](../../imgs/ui/reference/Square_after.png) |

**Satisfies:** [`Clickable`](#clickable), [`Drawable`](#drawable).

### Caption

```rlc
cls<StringLiteral Title> Caption
```

Writes a text that is always the same.

**Example:**

```rl
map to_scene:
    Game -> Column<Caption<"My game">, Field<Game.board>>
```

Put a fixed heading above the board.

| Before | After |
| --- | --- |
| ![Caption before](../../imgs/ui/reference/Caption_before.png) | ![Caption after](../../imgs/ui/reference/Caption_after.png) |

**Satisfies:** [`CanShowEmptyText`](#canshowemptytext), [`Drawable`](#drawable).

#### Methods of Caption

```rlc
fun shows_empty_text() -> Bool
```

### Unseen

```rlc
cls Unseen
```

Shows nothing. In a `Column` or a `Row` it leaves no gap. In a `Boxed`, it
leaves the empty box.

**Example:**

```rl
map to_scene:
    Unit.id -> Unseen
```

Hide the ID values. The enclosing layout keeps their titles.

| Before | After |
| --- | --- |
| ![Unseen before](../../imgs/ui/reference/Unseen_before.png) | ![Unseen after](../../imgs/ui/reference/Unseen_after.png) |

**Satisfies:** [`Drawable`](#drawable).

## Shapes and pictures

### Circle

```rlc
cls Circle:
    Int radius
    Int width
    Color color
```

A circle, with its radius in pixels. `width` is how thick the line is: with
0, the circle is filled. The example shows a red disc, and a circle of which
only the border is red.

**Example:**

```rl
map to_scene:
    Game -> Row<
        Ring<Circle{radius: 20, color: red}>,
        Ring<Circle{radius: 20, width: 4, color: red}>
    >
```

Compare a solid circle with a four-pixel outline.

| Before | After |
| --- | --- |
| ![Circle before](../../imgs/ui/reference/Circle_before.png) | ![Circle after](../../imgs/ui/reference/Circle_after.png) |

### Ring

```rlc
cls<Circle C> Ring
```

Draws a circle. It is always the same, and shows no variable of the game.

**Example:**

```rl
map to_scene:
    Game -> Row<Ring<Circle{radius: 20, width: 4, color: orange}>, Field<Game.turn>>
```

Place an orange ring beside the turn.

| Before | After |
| --- | --- |
| ![Ring before](../../imgs/ui/reference/Ring_before.png) | ![Ring after](../../imgs/ui/reference/Ring_after.png) |

**Satisfies:** [`Clickable`](#clickable), [`Drawable`](#drawable).

### Rectangle

```rlc
cls Rectangle:
    Int width
    Int height
    Color color
    # the color at the bottom, for a rectangle that changes slowly from `color`
    # at the top to this one
    Color fade
    # how round the corners are
    Int radius
    # how many pixels the shadow reaches around it. It takes no space
    Int shadow
```

A rectangle, with its size in pixels. Without a color, it has the color of
an empty `Square`.

**Example:**

```rl
map to_scene:
    Game -> Filled<Rectangle{width: 90, height: 40, color: green}>
```

Widen the green area to 90 pixels.

| Before | After |
| --- | --- |
| ![Rectangle before](../../imgs/ui/reference/Rectangle_before.png) | ![Rectangle after](../../imgs/ui/reference/Rectangle_after.png) |

### Filled

```rlc
cls<Rectangle R> Filled
```

Draws a rectangle filled with a color. In the example it is a green table
under the board.

**Example:**

```rl
map to_scene:
    Game -> Layers<
        Filled<Rectangle{width: 880, height: 600, color: green}>,
        Field<Game.board>
    >
```

Fill the area behind the board.

| Before | After |
| --- | --- |
| ![Filled before](../../imgs/ui/reference/Filled_before.png) | ![Filled after](../../imgs/ui/reference/Filled_after.png) |

**Satisfies:** [`Clickable`](#clickable), [`Drawable`](#drawable).

### Picture

```rlc
cls<StringLiteral File, Int Width, Int Height> Picture
```

Shows an image file, resized to `Width` by `Height` pixels. If the file is
missing, you see a box with its name.

**Example:**

```rl
map to_scene:
    Game -> Layers<Picture<"map.png", 880, 600>, Field<Game.board>>
```

Put a map behind the pieces.

| Before | After |
| --- | --- |
| ![Picture before](../../imgs/ui/reference/Picture_before.png) | ![Picture after](../../imgs/ui/reference/Picture_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### PictureOf

```rlc
cls<StringLiteral Pattern, Int Width, Int Height> PictureOf
```

Draws a variable of the game as an image. What the variable contains
replaces the `{}` in the name of the file: in the example, when a card is 7
you see cards/7.png.

The variable can be a number, a text or an enum. For an enum, its name is
used.

**Example:**

```rl
map to_scene:
    Game -> Field<Game.card, PictureOf<"cards/{}.png", 120, 190>>
```

Use the card number to choose a ship picture.

| Before | After |
| --- | --- |
| ![PictureOf before](../../imgs/ui/reference/PictureOf_before.png) | ![PictureOf after](../../imgs/ui/reference/PictureOf_after.png) |

**Satisfies:** [`Clickable`](#clickable), [`Drawable`](#drawable).

## Parts of the game

### Field

```rlc
cls<Q, Drawable... Kinds> Field:
    Kinds children...
```

Shows one field of a class. It looks as the rule for that field says. To
choose another look only here, write a widget after the path. The path starts at the shown type and
selects one field.

**Example:**

```rl
map to_scene:
    Game -> Column<
        Field<Game.board>,
        Field<Game.turn, Label<Text{prefix: "Turn "}>>
    >
```

Show only the board and turn.

| Before | After |
| --- | --- |
| ![Field before](../../imgs/ui/reference/Field_before.png) | ![Field after](../../imgs/ui/reference/Field_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### NamedFields

```rlc
cls<Paths...> NamedFields:
    Paths paths...
```

Shows some fields of a class, in the order of the list. The name of each
field is written before it.

**Example:**

```rl
map to_scene:
    Game -> NamedFields<Game.turn, Game.score>
```

Keep two named fields.

| Before | After |
| --- | --- |
| ![NamedFields before](../../imgs/ui/reference/NamedFields_before.png) | ![NamedFields after](../../imgs/ui/reference/NamedFields_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Unnamed

```rlc
cls Unnamed
```

Shows all the fields of a class without their names, one under the other. Each
one looks as its rule says. A class with one field and no rule looks like this.
On a Bool, Int, Float or String field, shows the value without its title.
To show only some of the fields, use `Field`.

**Example:**

```rl
map to_scene:
    # the board, and then the score
    Game -> Unnamed
```

Remove the board and score titles.

| Before | After |
| --- | --- |
| ![Unnamed before](../../imgs/ui/reference/Unnamed_before.png) | ![Unnamed after](../../imgs/ui/reference/Unnamed_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Fields

```rlc
cls<Drawable... Kinds> Fields:
    Kinds children...
```

Shows all the fields of a class, with their names. This is what a class with
several fields and no rule looks like, so you rarely write it. Each field looks
as its rule says.

**Example:**

```rl
map to_scene:
    Player -> Fields<>
```

Show the field names for each player.

| Before | After |
| --- | --- |
| ![Fields before](../../imgs/ui/reference/Fields_before.png) | ![Fields after](../../imgs/ui/reference/Fields_after.png) |

**Satisfies:** [`Drawable`](#drawable).

## Showing part of the time, and to one player

These widgets call a function that you write. It takes the game, or the part of
the game that the rule is about. For `Unit -> ...`, pass a free function
that takes a `Unit` or a method such as `Unit::health`. The shown unit
supplies the receiver.

If players must see different things, add an `Int` as the last argument. It
is the number of the player who is looking. It is -1 for somebody who sees
only what is public, and -2 for somebody who sees everything. The functions
that return a pixel can have it too.

### When

```rlc
cls<Function F, Drawable K, Drawable... Otherwise> When:
    K child
    Otherwise otherwise...
```

Shows the first widget while a function returns true, and the second one
while it returns false. Without a second widget, it shows nothing instead.

**Example:**

```rl
fun is_last(Game game) -> Bool:
    return game.turn == 10

map to_scene:
    Game -> When<is_last, Caption<"Last turn">, Field<Game.turn>>
```

Advance from turn seven to the last turn.

| Before | After |
| --- | --- |
| ![When before](../../imgs/ui/reference/When_before.png) | ![When after](../../imgs/ui/reference/When_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Switch

```rlc
cls<Drawable... Kinds> Switch:
    Kinds children...
```

Shows one of its widgets. A variable of the game chooses which one.

In the example, each square of `board` is a `BInt<0, 3>`, so it is 0, 1 or 2.
When it is 0 you see the first widget, an empty square. When it is 1 you see the
second, a red X, and when it is 2 the third, an O.

The variable must be a `BInt` or an enum. Write one widget for each number that
it can be, starting from the smallest, or for each name of the enum, in order.

**Example:**

```rl
using Mark = Switch<
    Square<Style{}>,
    Square<Style{text: "X", color: red}>,
    Square<Style{text: "O"}>
>

map to_scene:
    Game.board[Int][Int] -> Mark
```

Replace the values 0, 1 and 2 with empty, X and O squares.

| Before | After |
| --- | --- |
| ![Switch before](../../imgs/ui/reference/Switch_before.png) | ![Switch after](../../imgs/ui/reference/Switch_after.png) |

**Satisfies:** [`CanShowEmptyText`](#canshowemptytext), [`Clickable`](#clickable), [`Drawable`](#drawable).

#### Methods of Switch

```rlc
fun shows_empty_text() -> Bool
```

### CurrentValue

```rlc
cls CurrentValue
```

Shows what a variable of several types, such as `Unit | Door`, holds now. A
`Unit` looks as the rule for `Unit` says, and a `Door` as the rule for `Door`.
These variables look like this without a rule. Nothing is shown for `Nothing`.

**Example:**

```rl
map to_scene:
    # what is in front of the player: a Unit, a Door or Nothing
    Game.target -> Framed<CurrentValue>
    Unit -> Picture<"unit.png", 40, 40>
    Door -> Picture<"door.png", 40, 40>
```

Frame the picture for the active alternative.

| Before | After |
| --- | --- |
| ![CurrentValue before](../../imgs/ui/reference/CurrentValue_before.png) | ![CurrentValue after](../../imgs/ui/reference/CurrentValue_after.png) |

**Satisfies:** [`Clickable`](#clickable), [`Drawable`](#drawable).

### Computed

```rlc
cls<Function F, Drawable K> Computed:
    K child
```

Shows what a function returns, using the widget `K`. If the function has a
precondition, nothing is shown while it is false.

**Example:**

```rl
fun turns_left(Game game) -> Int:
    return 10 - game.turn

map to_scene:
    Game -> Computed<turns_left, Label<Text{suffix: " turns left"}>>
```

Calculate the number of turns remaining.

| Before | After |
| --- | --- |
| ![Computed before](../../imgs/ui/reference/Computed_before.png) | ![Computed after](../../imgs/ui/reference/Computed_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### ComputedFor

```rlc
cls<Function F, Drawable K, UIValue... Args> ComputedFor:
    K child
    Args args...
```

Shows what a function returns, as `Computed` does, but the function takes
more numbers after the game. They are written as the arguments of a click
are. In the example, the number is the selected unit, so this shows its
health.

While no unit is selected, nothing is shown.

A function with one more number gets the viewer in it, as those of `Computed`
do. Check it before you return a secret, such as a card in a `Tooltip`. With a
precondition, nothing is shown while it is false.

**Example:**

```rl
fun health_of(Game game, Int unit) -> Int:
    return game.units[unit].health

map to_scene:
    Game -> ComputedFor<health_of, Label<Text{prefix: "Health "}>, Selected<"unit">>
```

Select the middle unit to read its health.

| Before | After |
| --- | --- |
| ![ComputedFor before](../../imgs/ui/reference/ComputedFor_before.png) | ![ComputedFor after](../../imgs/ui/reference/ComputedFor_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Disc

```rlc
cls<Function F, Circle C, Drawable K> Disc:
    K child
```

Draws a circle with a widget in the middle. A function gives the radius in
pixels, and the radius of `C` is not used. In the example, a unit with more
health gets a larger circle.

If the function has a precondition, nothing is shown while it is false.

**Example:**

```rl
fun size_of(Unit unit) -> Int:
    return 10 + unit.health

map to_scene:
    Unit -> Disc<size_of, Circle{color: blue}, Field<Unit.health>>
```

Size the discs by health.

| Before | After |
| --- | --- |
| ![Disc before](../../imgs/ui/reference/Disc_before.png) | ![Disc after](../../imgs/ui/reference/Disc_after.png) |

**Satisfies:** [`Clickable`](#clickable), [`Drawable`](#drawable).

### Tinted

```rlc
cls<Function F, Drawable K> Tinted:
    K child
```

Gives a color that depends on the game to the widgets inside. A function
returns it, as an `Rgb` or as a name such as `Palette::red`. The widgets
inside have it where you write the color `tint`: in a `Circle`, a
`Rectangle`, a `Style`, a `Stroke`, an `Area` or a `Sizes`. In the example,
the units of the first player are blue and the others are red.

If the function has a precondition, nothing is shown while it is false.

**Example:**

```rl
fun owner_color(Unit unit) -> Rgb:
    if unit.owner == 0:
        return rgb(52, 112, 205)
    return rgb(190, 62, 70)

map to_scene:
    Unit -> Tinted<owner_color, Row<
        Ring<Circle{radius: 20, color: tint}>,
        WithSizes<Sizes{color: tint}, Field<Unit.health>>
    >>
```

Tint the symbol and number by owner.

| Before | After |
| --- | --- |
| ![Tinted before](../../imgs/ui/reference/Tinted_before.png) | ![Tinted after](../../imgs/ui/reference/Tinted_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Stroke

```rlc
cls Stroke:
    Int width
    Color color
```

How to draw a `Polygon`. `width` is how thick the line is: with 0, the shape
is filled.

Join the three shoreline points in blue.

| Before | After |
| --- | --- |
| ![Stroke before](../../imgs/ui/reference/Stroke_before.png) | ![Stroke after](../../imgs/ui/reference/Stroke_after.png) |

### Polygon

```rlc
cls<Function F, Stroke S> Polygon
```

Draws a shape. A function returns its corners, in order, as a list of any
class with the fields `x` and `y`. In the example it is a blue triangle.

The corners are pixels from the top left of the `Layers` that holds the
shape. In a `PlacedAt` they are counted from the place of the element. If
the function has a precondition, nothing is shown while it is false.

**Example:**

```rl
fun shore(Game game) -> Vector<Pixel>:
    let corners : Vector<Pixel>
    corners.append(pixel(30, 4))
    corners.append(pixel(56, 50))
    corners.append(pixel(4, 50))
    return corners

map to_scene:
    Game -> Layers<Field<Game.board>, Polygon<shore, Stroke{color: blue}>>
```

Join the three shoreline points in blue.

| Before | After |
| --- | --- |
| ![Polygon before](../../imgs/ui/reference/Polygon_before.png) | ![Polygon after](../../imgs/ui/reference/Polygon_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### OwnerOnly

```rlc
cls<Drawable K, Drawable... Otherwise> OwnerOnly:
    K child
    Otherwise otherwise...
```

Shows the first widget to the player who owns something, and the second one
to the others. Without a second widget, the others see nothing. Use it for
the cards in a hand.

What is drawn must have a field `owner`, with the number of the player, or
-1 when everyone can see it. `HiddenInformation` has one.

**Example:**

```rl
map to_scene:
    HiddenInformation<Card> -> OwnerOnly<Field<HiddenInformation<Card>.value>, Caption<"a card">>
```

Compare the opponent’s view with the owner’s view.

| Before | After |
| --- | --- |
| ![OwnerOnly before](../../imgs/ui/reference/OwnerOnly_before.png) | ![OwnerOnly after](../../imgs/ui/reference/OwnerOnly_after.png) |

**Satisfies:** [`Drawable`](#drawable).

## Layout

### Column

```rlc
cls<Drawable... Kinds> Column:
    Kinds children...
```

Puts widgets one under the other.

**Example:**

```rl
map to_scene:
    Game -> Column<Caption<"My game">, Field<Game.board>, Field<Game.score>>
```

Stack the heading, board and score.

| Before | After |
| --- | --- |
| ![Column before](../../imgs/ui/reference/Column_before.png) | ![Column after](../../imgs/ui/reference/Column_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`Lined`](#lined).

### Row

```rlc
cls<Drawable... Kinds> Row:
    Kinds children...
```

Puts widgets side by side.

**Example:**

```rl
map to_scene:
    Game -> Row<Field<Game.board>, Field<Game.score>>
```

Move the score to the right of the board.

| Before | After |
| --- | --- |
| ![Row before](../../imgs/ui/reference/Row_before.png) | ![Row after](../../imgs/ui/reference/Row_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`Lined`](#lined).

### Wrap

```rlc
cls<Int Width, Drawable... Kinds> Wrap:
    Kinds children...
```

Puts widgets side by side, and starts a new line after `Width` pixels. A
list or a row of buttons inside of it can also continue on the next line.

**Example:**

```rl
map to_scene:
    Game -> Wrap<300, LegalButtons<GameWait, GamePaint>>
```

Wrap the legal actions in a narrow window.

| Before | After |
| --- | --- |
| ![Wrap before](../../imgs/ui/reference/Wrap_before.png) | ![Wrap after](../../imgs/ui/reference/Wrap_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Layers

```rlc
cls<Drawable... Kinds> Layers:
    Kinds children...
```

Draws widgets on top of each other. The first is at the bottom.

**Example:**

```rl
map to_scene:
    Game -> Layers<Picture<"map.png", 880, 600>, Field<Game.score>>
```

Draw the score over the map.

| Before | After |
| --- | --- |
| ![Layers before](../../imgs/ui/reference/Layers_before.png) | ![Layers after](../../imgs/ui/reference/Layers_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Grid

```rlc
cls<Int Columns, Drawable... Kinds> Grid:
    Kinds children...
```

Shows an array in rows, with `Columns` elements in each. The elements look
as their rule says, or as the widget after `Columns`.

**Example:**

```rl
map to_scene:
    # two rows of three
    Game.hand -> Grid<3, Label<Text{}>>
```

Arrange six cards in two rows of three.

| Before | After |
| --- | --- |
| ![Grid before](../../imgs/ui/reference/Grid_before.png) | ![Grid after](../../imgs/ui/reference/Grid_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Grid2D

```rlc
cls Grid2D
```

Shows a board: an array of rows, such as `Int[3][3]`. The squares look as
their own rule says.

**Example:**

```rl
map to_scene:
    Game.board -> Grid2D
    Game.board[Int][Int] -> Label<Text{}>
```

Keep each row of the board on its own line.

| Before | After |
| --- | --- |
| ![Grid2D before](../../imgs/ui/reference/Grid2D_before.png) | ![Grid2D after](../../imgs/ui/reference/Grid2D_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### List

```rlc
cls<Drawable... Kinds> List:
    Kinds children...
```

Shows the elements of a list one under the other. They look as their rule
says, or as the widget that you write here.

**Example:**

```rl
map to_scene:
    Game -> Field<Game.units, List<Field<Unit.health>>>
```

List the health of each unit vertically.

| Before | After |
| --- | --- |
| ![List before](../../imgs/ui/reference/List_before.png) | ![List after](../../imgs/ui/reference/List_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`Lined`](#lined).

### Scatter

```rlc
cls<X, Y, Drawable... Kinds> Scatter:
    Kinds children...
```

Puts each element of a list on a square of a board. `X` and `Y` are the
paths to the fields of the element that hold its column and its row. Write
it after the board in `Layers`, to draw the pieces over it.

The elements look as their rule says, or as the widget after `Y`.

**Example:**

```rl
map to_scene:
    Game -> Layers<
        Field<Game.board, Grid2D>,
        Field<Game.units, Scatter<Unit.x, Unit.y, Field<Unit.health>>>
    >
```

Place each health value in its grid cell.

| Before | After |
| --- | --- |
| ![Scatter before](../../imgs/ui/reference/Scatter_before.png) | ![Scatter after](../../imgs/ui/reference/Scatter_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`Movable`](#movable).

### Placed

```rlc
cls<Function X, Function Y, Drawable... Kinds> Placed:
    Kinds children...
```

Puts each element of a list at a pixel, for example on a map. Two functions
give the pixel: one returns x and the other y. They take the game and the
number of the element, starting from 0.

Elements at the same pixel go side by side, unless it is in a `Stacked`. If
a function has a precondition, the elements for which it is false are not
shown.

**Example:**

```rl
fun unit_x(Game game, Int unit) -> Int:
    return 20 + (game.units[unit].x * 40)

fun unit_y(Game game, Int unit) -> Int:
    return 20 + (game.units[unit].y * 40)

map to_scene:
    Game -> Layers<
        Picture<"map.png", 880, 600>,
        Field<Game.units, Placed<unit_x, unit_y, Field<Unit.health>>>
    >
```

Place unit health at the map coordinates.

| Before | After |
| --- | --- |
| ![Placed before](../../imgs/ui/reference/Placed_before.png) | ![Placed after](../../imgs/ui/reference/Placed_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`GivesPixels`](../ui/show.md#givespixels), [`Movable`](#movable), [`Placement`](#placement).

### PlacedAt

```rlc
cls<Function F, Drawable... Kinds> PlacedAt:
    Kinds children...
```

Puts each element of a list at a pixel, as `Placed` does, but with one
function. It returns any class with the fields `x` and `y`.

**Example:**

```rl
cls Pixel:
    Int x
    Int y

fun unit_at(Game game, Int unit) -> Pixel:
    let place : Pixel
    place.x = 20 + (game.units[unit].x * 40)
    place.y = 20 + (game.units[unit].y * 40)
    return place

map to_scene:
    Game -> Layers<
        Picture<"map.png", 880, 600>,
        Field<Game.units, PlacedAt<unit_at, Field<Unit.health>>>
    >
```

Place unit health at the map coordinates.

| Before | After |
| --- | --- |
| ![PlacedAt before](../../imgs/ui/reference/PlacedAt_before.png) | ![PlacedAt after](../../imgs/ui/reference/PlacedAt_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`GivesPixels`](../ui/show.md#givespixels), [`Movable`](#movable), [`Placement`](#placement).

### Placement

```rlc
trait<T> Placement:
    fun _is_placement(T kind)
```

What you can put in a `Stacked` or in an `EveryIndex`: a `Placed`, a `PlacedAt`,
or the other of the two.

At the same position, the front unit covers the one behind it.

| Before | After |
| --- | --- |
| ![Placement before](../../imgs/ui/reference/Placement_before.png) | ![Placement after](../../imgs/ui/reference/Placement_after.png) |

**Satisfied by:** [`EveryIndex`](#everyindex), [`Placed`](#placed), [`PlacedAt`](#placedat), [`Stacked`](#stacked).

### Lined

```rlc
trait<T> Lined:
    fun _is_lined(T kind)
```

What you can put in a `Centered`: a `Row`, a `Column`, a `List` or a `Titled`.

Align the coin count with the center of the disc.

| Before | After |
| --- | --- |
| ![Lined before](../../imgs/ui/reference/Lined_before.png) | ![Lined after](../../imgs/ui/reference/Lined_after.png) |

**Satisfied by:** [`Column`](#column), [`List`](#list), [`Row`](#row), [`Titled`](#titled).

### Centered

```rlc
cls<Lined K> Centered:
    K child
```

Puts the widgets of a `Row` at the middle of its height, instead of at the top,
and those of a `Column` at the middle of its width, instead of at the left.

**Example:**

```rl
map to_scene:
    Game -> Centered<Row<Picture<"coin.png", 40, 40>, Field<Game.coins>>>
```

Align the coin count with the center of the disc.

| Before | After |
| --- | --- |
| ![Centered before](../../imgs/ui/reference/Centered_before.png) | ![Centered after](../../imgs/ui/reference/Centered_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Stacked

```rlc
cls<Placement K> Stacked:
    K child
```

Draws the elements of a `Placed` or a `PlacedAt` that are at the same pixel
on top of each other. Without it, they go side by side. `unit_at` is the
function in the example of `PlacedAt`.

**Example:**

```rl
map to_scene:
    Game.units -> Stacked<PlacedAt<unit_at, Field<Unit.health>>>
```

At the same position, the front unit covers the one behind it.

| Before | After |
| --- | --- |
| ![Stacked before](../../imgs/ui/reference/Stacked_before.png) | ![Stacked after](../../imgs/ui/reference/Stacked_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`Movable`](#movable), [`Placement`](#placement).

### EveryIndex

```rlc
cls<Placement K> EveryIndex:
    K child
```

For a list inside of a list. The function of a `Placed` or a `PlacedAt`
normally takes only the number of the element. In an `EveryIndex` it also
takes the numbers of the lists around it, first the outermost. In the
example, `card_at` takes the number of the player and the number of the
card.

**Example:**

```rl
fun card_at(Game game, Int player, Int card) -> Pixel:
    let place : Pixel
    place.x = 20 + (card * 40)
    place.y = 20 + (player * 60)
    return place

map to_scene:
    Game.players[Int].cards -> EveryIndex<PlacedAt<card_at, Label<Text{}>>>
```

Use both player and card indices to place the hands.

| Before | After |
| --- | --- |
| ![EveryIndex before](../../imgs/ui/reference/EveryIndex_before.png) | ![EveryIndex after](../../imgs/ui/reference/EveryIndex_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`Movable`](#movable), [`Placement`](#placement).

### Movable

```rlc
trait<T> Movable:
    fun _is_movable(T kind)
```

What you can put in a `Glides`: a `Scatter` or a `Placement`.

Catch the left ship halfway through its 300 ms move.

| Before | After |
| --- | --- |
| ![Movable before](../../imgs/ui/reference/Movable_before.png) | ![Movable after](../../imgs/ui/reference/Movable_after.png) |

**Satisfied by:** [`EveryIndex`](#everyindex), [`Placed`](#placed), [`PlacedAt`](#placedat), [`Scatter`](#scatter), [`Stacked`](#stacked).

### Glides

```rlc
cls<Int Milliseconds, Movable K> Glides:
    K child
```

Moves the elements of a `Scatter`, a `Placed` or a `PlacedAt` to their new
place, instead of showing them there at once. `Milliseconds` is how long it
takes. The game does not wait for it. `unit_at` is the function in the
example of `PlacedAt`.

An element is known by its number in the list. Use an array, or a list from
which you only remove the last element. Otherwise the elements after one that
is removed take its number, and seem to move to the next place. An element
that was not shown before appears at its place.

**Example:**

```rl
map to_scene:
    Game.units -> Glides<300, PlacedAt<unit_at, Field<Unit.health>>>
```

Catch the left ship halfway through its 300 ms move.

| Before | After |
| --- | --- |
| ![Glides before](../../imgs/ui/reference/Glides_before.png) | ![Glides after](../../imgs/ui/reference/Glides_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Functions

```rlc
fun<T, Int Columns, Int Rows> matrix_layout(
    T[Columns][Rows] matrix
) -> Grid<1, Grid<Columns>>
```

Returns the two grids that draw a `Grid2D`: one for the rows, and one for the
squares of a row.

## Decoration

### Titled

```rlc
cls<StringLiteral Title, Drawable K> Titled:
    K child
```

Writes a text before a widget.

**Example:**

```rl
map to_scene:
    Game -> Titled<"Turn ", Field<Game.turn>>
```

Add a title to the turn.

| Before | After |
| --- | --- |
| ![Titled before](../../imgs/ui/reference/Titled_before.png) | ![Titled after](../../imgs/ui/reference/Titled_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`Lined`](#lined).

### Area

```rlc
cls Area:
    # the smallest size of the box
    Int width
    Int height
    # the space between the border and what is inside
    Int padding
    # how round the corners are
    Int radius
    # the background. Without it, you see what is behind the box
    Color color
    # the line around the box. Without it, there is no line
    Color border
    # whether what is inside goes in the middle, instead of the top left
    Bool centered
    # the color at the bottom, for a background that changes slowly from `color`
    # at the top to this one
    Color fade
    # how many pixels the shadow reaches around the box. It takes no space, and
    # needs a `color`
    Int shadow
```

The box of a `Boxed`, in pixels.

Give the score padding and a rounded yellow background.

| Before | After |
| --- | --- |
| ![Area before](../../imgs/ui/reference/Area_before.png) | ![Area after](../../imgs/ui/reference/Area_after.png) |

### Boxed

```rlc
cls<Area A, Drawable K> Boxed:
    K child
```

Draws a box around a widget.

**Example:**

```rl
map to_scene:
    Game -> Boxed<Area{padding: 10, radius: 8, color: yellow}, Field<Game.score>>
```

Give the score padding and a rounded yellow background.

| Before | After |
| --- | --- |
| ![Boxed before](../../imgs/ui/reference/Boxed_before.png) | ![Boxed after](../../imgs/ui/reference/Boxed_after.png) |

The box hides together with what is inside, as with a `When`. Only a box around
`Unseen` itself stays, with the size of its `Area`: an empty place that can still
be clicked. In the example, 0 is an empty square of a board that is a picture.

**Example:**

```rl
map to_scene:
    Game.board[Int] -> Switch<Boxed<Area{width: 60, height: 60}, Unseen>, Picture<"cross.png", 60, 60>>
```

Reserve space for an empty cell beside the mark.

| Before | After |
| --- | --- |
| ![Boxed before](../../imgs/ui/reference/Boxed2_before.png) | ![Boxed after](../../imgs/ui/reference/Boxed2_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### WithSizes

```rlc
cls<Sizes S, Drawable K> WithSizes:
    K child
```

Changes the sizes, the font or the text color of the widgets inside.

**Example:**

```rl
map to_scene:
    Game -> WithSizes<Sizes{font: 44, weight: bold}, Field<Game.score>>
```

Enlarge the score and make it bold.

| Before | After |
| --- | --- |
| ![WithSizes before](../../imgs/ui/reference/WithSizes_before.png) | ![WithSizes after](../../imgs/ui/reference/WithSizes_after.png) |

**Satisfies:** [`CanShowEmptyText`](#canshowemptytext), [`Drawable`](#drawable).

#### Methods of WithSizes

```rlc
fun shows_empty_text() -> Bool
```

### WithButtons

```rlc
cls<Buttons B, Drawable K> WithButtons:
    K child
```

Changes how the buttons inside look: each `Button`, `Framed`, and those of an
`ActionButtons`.

**Example:**

```rl
map to_scene:
    Game -> WithButtons<Buttons{color: orange, fade: red, radius: 12, shadow: 6}, Button<"Wait", OnClick<GameWait>>>
```

Apply a gradient, rounded corners and a shadow.

| Before | After |
| --- | --- |
| ![WithButtons before](../../imgs/ui/reference/WithButtons_before.png) | ![WithButtons after](../../imgs/ui/reference/WithButtons_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Framed

```rlc
cls<Drawable K> Framed:
    K child
```

Draws a widget on the background of a button. With a `WithEvents` around it,
you get a button that shows anything, not only a text.

**Example:**

```rl
map to_scene:
    Game -> WithEvents<Framed<Field<Game.score>>, OnClick<GameWait>>
```

Make the score look and act like a button.

| Before | After |
| --- | --- |
| ![Framed before](../../imgs/ui/reference/Framed_before.png) | ![Framed after](../../imgs/ui/reference/Framed_after.png) |

**Satisfies:** [`Clickable`](#clickable), [`Drawable`](#drawable).

### Unmarked

```rlc
cls<Drawable K> Unmarked:
    K child
```

Leaves out the borders that show what can be clicked. Use it when nearly
everything can. The borders of what is selected and of what is under the
mouse stay.

**Example:**

```rl
map to_scene:
    Game -> Unmarked<Field<Game.board>>
```

Keep the clicks but hide the legal move outlines.

| Before | After |
| --- | --- |
| ![Unmarked before](../../imgs/ui/reference/Unmarked_before.png) | ![Unmarked after](../../imgs/ui/reference/Unmarked_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### InputBlocking

```rlc
cls<Drawable K> InputBlocking:
    K child
```

Keeps the mouse from what is behind a widget, such as a menu over a board.
Without it, a click goes to the topmost widget with a legal action, even if
something is drawn over it, so that a unit does not hide its square.

What is behind gets no clicks, no `OnHover` and no tooltip, and a `Viewport`
there does not move. What is inside works as usual, and so does what the
`InputBlocking` itself is in. Only the rectangle of the widget is blocked, and
only while it shows.

**Example:**

```rl
using Menu = Boxed<Area{width: 300, height: 200, color: white}, Field<Game.offers>>

map to_scene:
    Game -> Layers<Field<Game.board>, When<is_trading, InputBlocking<Menu>>>
```

Open a menu that blocks clicks on the cells it covers.

| Before | After |
| --- | --- |
| ![InputBlocking before](../../imgs/ui/reference/InputBlocking_before.png) | ![InputBlocking after](../../imgs/ui/reference/InputBlocking_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Tooltip

```rlc
cls<StringLiteral Name, Drawable K> Tooltip:
    K child
```

Shows a widget beside the mouse, while the mouse is over something. An
`OnHover` with the same name says over what. In the example, you see the
health of the unit under the mouse.

**Example:**

```rl
fun health_of(Game game, Int unit) -> Int:
    return game.units[unit].health

map to_scene:
    Game -> Layers<
        Field<Game.units>,
        Tooltip<"looked", ComputedFor<health_of, Label<Text{}>, Selected<"looked">>>
    >
    Unit -> Field<Unit.color, Switch<Square<Style{text: "R"}>, Square<Style{text: "B"}>>>

map simulation_events:
    for<I> Game.units[I] -> OnHover<Select<"looked">, I>
```

Hover over the first unit to reveal its health.

| Before | After |
| --- | --- |
| ![Tooltip before](../../imgs/ui/reference/Tooltip_before.png) | ![Tooltip after](../../imgs/ui/reference/Tooltip_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### WithTooltip

```rlc
cls<Drawable K, Drawable Tip> WithTooltip:
    K child
    Tip tip
```

Shows a widget, and another one beside the mouse while the mouse rests on the
first. Both show the same value. In the example, a card that is too small to
read is shown three times as large, and its price below it.

Nothing beside the mouse can be clicked. To show a secret only to its owner,
put it in an `OwnerOnly`. Use `Tooltip` for something that depends on more than
this value.

**Example:**

```rl
using Look = Field<Card.kind, PictureOf<"cards/{}.png", 90, 126>>

map to_scene:
    Card -> WithTooltip<Look, Column<Scaled<300, Look>, Titled<"Price ", Field<Card.price>>>>
```

Rest the pointer on the ship to see its price.

| Before | After |
| --- | --- |
| ![WithTooltip before](../../imgs/ui/reference/WithTooltip_before.png) | ![WithTooltip after](../../imgs/ui/reference/WithTooltip_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Scaled

```rlc
cls<Int Percent, Drawable K> Scaled:
    K child
```

Makes a widget larger or smaller, with everything in it. The number is in
percent, so 200 is twice as large. Texts and pictures stay sharp.

**Example:**

```rl
map to_scene:
    Game -> Row<Field<Game.map>, Scaled<50, Field<Game.discarded>>>
```

Draw the second map at half size.

| Before | After |
| --- | --- |
| ![Scaled before](../../imgs/ui/reference/Scaled_before.png) | ![Scaled after](../../imgs/ui/reference/Scaled_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### View

```rlc
cls View:
    # the size of the window, in pixels
    Int width
    Int height
    # how large the player can make what is inside, in percent. Without it, 400
    Int max_zoom
    # how large it is at first, in percent. Without it, all of it shows
    Int start_zoom
```

The window of a `Viewport`.

Zoom in while keeping a fixed viewing area.

| Before | After |
| --- | --- |
| ![View before](../../imgs/ui/reference/View_before.png) | ![View after](../../imgs/ui/reference/View_after.png) |

### Viewport

```rlc
cls<View S, Drawable K> Viewport:
    K child
```

A window onto something larger, such as a map. The wheel of the mouse or two
fingers zoom in and out, and dragging moves around. Two clicks on something
that cannot be clicked show again what was there at first.

Clicks work as usual, on what the player sees. What the player looks at is no
part of the game: it is no action, and other players do not see it.

**Example:**

```rl
map to_scene:
    Game -> Row<Viewport<View{width: 600, height: 400}, Field<Game.map>>, Field<Game.hand>>
```

Zoom in while keeping a fixed viewing area.

| Before | After |
| --- | --- |
| ![Viewport before](../../imgs/ui/reference/Viewport_before.png) | ![Viewport after](../../imgs/ui/reference/Viewport_after.png) |

**Satisfies:** [`Drawable`](#drawable).

## Clicks

### Button

```rlc
cls<StringLiteral Title, Event... Handlers> Button:
    Handlers handlers...
```

A button with a text. The events after the text say what it does.

**Example:**

```rl
map to_scene:
    Game -> Column<Field<Game.board>, Button<"I am done", OnClick<GameWait>>>
```

Add an action below the board.

| Before | After |
| --- | --- |
| ![Button before](../../imgs/ui/reference/Button_before.png) | ![Button after](../../imgs/ui/reference/Button_after.png) |

**Satisfies:** [`Clickable`](#clickable), [`Drawable`](#drawable), [`HasEvents`](../ui/emittable.md#hasevents), [`ShowsEvents`](../ui/show.md#showsevents).

### WithEvents

```rlc
cls<Drawable K, Event... Handlers> WithEvents:
    K child
    Handlers handlers...
```

Makes a widget clickable. Use it for a widget that shows no part of the
game. For a part of the game, write a rule of `simulation_events` instead.

**Example:**

```rl
map to_scene:
    Game -> WithEvents<Ring<Circle{radius: 20, color: red}>, OnClick<GameWait>>
```

The green outline marks an available click.

| Before | After |
| --- | --- |
| ![WithEvents before](../../imgs/ui/reference/WithEvents_before.png) | ![WithEvents after](../../imgs/ui/reference/WithEvents_after.png) |

**Satisfies:** [`CanShowEmptyText`](#canshowemptytext), [`Drawable`](#drawable), [`HasEvents`](../ui/emittable.md#hasevents), [`ShowsEvents`](../ui/show.md#showsevents).

#### Methods of WithEvents

```rlc
fun shows_empty_text() -> Bool
```

## Buttons made from actions

### ActionButtons

```rlc
cls<Actions...> ActionButtons:
    Actions items...
```

Makes buttons for actions. The text comes from the name of the action:
`GameEndMove` gives "End move".

If the action has an argument, you get a button for each of its values. If
it has more than one, `map argument` must say where the others come from. A
button that is not legal now is pale.

**Example:**

```rl
map to_scene:
    Game -> Column<Field<Game.board>, ActionButtons<GameEndMove, GamePaint>>
```

Add a button for each action and paint color.

| Before | After |
| --- | --- |
| ![ActionButtons before](../../imgs/ui/reference/ActionButtons_before.png) | ![ActionButtons after](../../imgs/ui/reference/ActionButtons_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### LegalButtons

```rlc
cls<Actions...> LegalButtons:
    Actions items...
```

Makes the same buttons as `ActionButtons`, but leaves out those that are not
legal now.

**Example:**

```rl
map to_scene:
    Game -> Column<Field<Game.board>, LegalButtons<GameEndMove, GamePaint>>
```

Leave out the unavailable blue paint action.

| Before | After |
| --- | --- |
| ![LegalButtons before](../../imgs/ui/reference/LegalButtons_before.png) | ![LegalButtons after](../../imgs/ui/reference/LegalButtons_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### ActionSpots

```rlc
cls<Action, Function X, Function Y, Drawable K> ActionSpots:
    Action action
    K child
```

Shows where an action can be made, and makes it when you click there. Every
legal choice of the arguments gets a spot. In the example, there is a circle
on each square that can be marked.

Two functions give the pixel of a spot, one for x and one for y. They take
the game and the arguments of the action. Spots at the same pixel go side by
side. If `map argument` has a rule for an argument, the spots use only that
value.

**Example:**

```rl
fun square_x(Game game, Int x, Int y) -> Int:
    return 20 + (x * 40)

fun square_y(Game game, Int x, Int y) -> Int:
    return 20 + (y * 40)

map to_scene:
    Game -> Layers<
        Field<Game.board>,
        ActionSpots<GameMark, square_x, square_y, Ring<Circle{radius: 16, width: 4}>>
    >
```

Only empty cells offer a move.

| Before | After |
| --- | --- |
| ![ActionSpots before](../../imgs/ui/reference/ActionSpots_before.png) | ![ActionSpots after](../../imgs/ui/reference/ActionSpots_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`GivesPixels`](../ui/show.md#givespixels).

### ActionSpotsAt

```rlc
cls<Action, Function F, Drawable K> ActionSpotsAt:
    Action action
    K child
```

Shows where an action can be made, as `ActionSpots` does, but with one
function for the pixel. It returns any class with the fields `x` and `y`, as
in `PlacedAt`.

**Example:**

```rl
fun square_at(Game game, Int x, Int y) -> Pixel:
    let place : Pixel
    place.x = 20 + (x * 40)
    place.y = 20 + (y * 40)
    return place

map to_scene:
    Game -> Layers<
        Field<Game.board>,
        ActionSpotsAt<GameMark, square_at, Ring<Circle{radius: 16, width: 4}>>
    >
```

Only empty cells offer a move.

| Before | After |
| --- | --- |
| ![ActionSpotsAt before](../../imgs/ui/reference/ActionSpotsAt_before.png) | ![ActionSpotsAt after](../../imgs/ui/reference/ActionSpotsAt_after.png) |

**Satisfies:** [`Drawable`](#drawable), [`GivesPixels`](../ui/show.md#givespixels).

### ActionTitle

```rlc
cls ActionTitle
```

Writes the name of an action, such as "End move" for `GameEndMove`. Use it
in `button_content` and in `ActionSpots`, which show actions.

**Example:**

```rl
map button_content:
    GameEndMove -> Row<Picture<"flag.png", 20, 20>, ActionTitle>
```

Keep the action name next to an icon.

| Before | After |
| --- | --- |
| ![ActionTitle before](../../imgs/ui/reference/ActionTitle_before.png) | ![ActionTitle after](../../imgs/ui/reference/ActionTitle_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### button_content

```rlc
map button_content -> Drawable:
    for<T> T -> ActionTitle
```

What a button of `ActionButtons` shows. Without a rule, it is the name of the
action. The widget shows the action, so a `Field` shows one of its arguments. In
the example, each button of `GamePaint` shows its color.

**Example:**

```rl
map button_content:
    GameWait -> Caption<"Stay in the harbor">
    GamePaint -> Row<Caption<"Use">, Field<GamePaint.color>>
```

Customize the face of each action button.

| Before | After |
| --- | --- |
| ![button_content before](../../imgs/ui/reference/button_content_before.png) | ![button_content after](../../imgs/ui/reference/button_content_after.png) |

## Animations

### Animation

```rlc
cls<Action, Function F> Animation:
    Action action
```

Plays an animation when an action is made. Put it in a `Layers`, over the board.

You write a function that returns what to show. It takes the game before the
action, and the action. What it returns is drawn by the rule for its type. If it
returns a list, all of its elements play at the same time. In the example, a
shot goes from one unit to another, and then explodes.

Pixels are counted from the top left of the `Layers`. The game does not wait for
the animation, and you can click through it. If the function has a precondition,
nothing plays while it is false.

**Example:**

```rl
cls Pixel:
    Int x
    Int y

cls Shot:
    Pixel start
    Pixel end

fun pixel_of(Unit unit) -> Pixel:
    let place : Pixel
    place.x = unit.x * 40
    place.y = unit.y * 40
    return place

fun shot(Game game, GameShoot action) -> Shot:
    let result : Shot
    result.start = pixel_of(game.units[action.unit])
    result.end = pixel_of(game.units[action.target])
    return result

map to_scene:
    Game -> Layers<Field<Game.board>, Animation<GameShoot, shot>>
    Shot -> Layers<
        Lasts<400, Travels<Shot.start, Shot.end, Ring<Circle{radius: 4, color: yellow}>>>,
        Delayed<400, Lasts<250, Expands<Shot.end, Circle{radius: 20, color: orange}>>>
    >
```

The shot travels first, then expands at the target.

| Before | After |
| --- | --- |
| ![Animation before](../../imgs/ui/reference/Animation_before.png) | ![Animation after](../../imgs/ui/reference/Animation_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### animated_value

```rlc
map animated_value:
    for<T> T -> T
    for<T> Vector<T> -> T
    for<T, Int N> T[N] -> T
    for<T, Int N> BoundedVector<T, N> -> T
```

What an `Animation` draws: what its function returns or, if that is a list, each
of its elements.

The shot travels first, then expands at the target.

| Before | After |
| --- | --- |
| ![animated_value before](../../imgs/ui/reference/animated_value_before.png) | ![animated_value after](../../imgs/ui/reference/animated_value_after.png) |

### Lasts

```rlc
cls<Int Milliseconds, Drawable K> Lasts:
    K child
```

Shows a widget for some milliseconds, then removes it. Everything in an
animation must be in a `Lasts`, or it is not shown. `Shot` is the class in
the example of `Animation`.

**Example:**

```rl
map to_scene:
    Shot -> Lasts<400, Travels<Shot.start, Shot.end, Ring<Circle{radius: 4, color: yellow}>>>
```

The yellow shot disappears after 400 ms.

| Before | After |
| --- | --- |
| ![Lasts before](../../imgs/ui/reference/Lasts_before.png) | ![Lasts after](../../imgs/ui/reference/Lasts_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Delayed

```rlc
cls<Int Milliseconds, Drawable K> Delayed:
    K child
```

Waits some milliseconds before it shows a widget. In the example, the
explosion starts when the shot arrives.

**Example:**

```rl
map to_scene:
    Shot -> Layers<
        Lasts<400, Travels<Shot.start, Shot.end, Ring<Circle{radius: 4}>>>,
        Delayed<400, Lasts<250, Expands<Shot.end, Circle{radius: 20, color: orange}>>>
    >
```

Start the impact 400 ms after firing.

| Before | After |
| --- | --- |
| ![Delayed before](../../imgs/ui/reference/Delayed_before.png) | ![Delayed after](../../imgs/ui/reference/Delayed_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Travels

```rlc
cls<Start, End, Drawable K> Travels:
    K child
```

Moves a widget in a straight line. `Start` and `End` are paths to two
fields that hold pixels. In the example, a `Shot` has the fields `start` and
`end`, and the arrow goes from one to the other.

**Example:**

```rl
map to_scene:
    Shot -> Lasts<400, Travels<Shot.start, Shot.end, Picture<"arrow.png", 30, 30>>>
```

A ship icon travels between the two positions.

| Before | After |
| --- | --- |
| ![Travels before](../../imgs/ui/reference/Travels_before.png) | ![Travels after](../../imgs/ui/reference/Travels_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Rises

```rlc
cls<At, Int Pixels, Drawable K> Rises:
    K child
```

Shows a widget that moves up by some pixels, like the points you win. `At`
is the path to the field that holds the first pixel. In the example it is
the field `end` of a `Shot`.

**Example:**

```rl
map to_scene:
    Shot -> Lasts<800, Rises<Shot.end, 30, Caption<"Hit!">>>
```

The hit message rises over the target.

| Before | After |
| --- | --- |
| ![Rises before](../../imgs/ui/reference/Rises_before.png) | ![Rises after](../../imgs/ui/reference/Rises_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Follows

```rlc
cls<Function F, Drawable K> Follows:
    K child
```

Moves a widget along any path. A function gives the pixel at each moment. It
takes what is drawn, here a `Shot`, and a number that goes from 0 at the
start to 1000 at the end. In the example, the circle falls faster and
faster.

**Example:**

```rl
fun falls(Shot shot, Int progress) -> Pixel:
    let place = shot.start
    place.y = place.y + ((progress * progress) / 10000)
    return place

map to_scene:
    Shot -> Lasts<600, Follows<falls, Ring<Circle{radius: 6}>>>
```

Follow the falling path at 40 and 540 ms.

| Before | After |
| --- | --- |
| ![Follows before](../../imgs/ui/reference/Follows_before.png) | ![Follows after](../../imgs/ui/reference/Follows_after.png) |

**Satisfies:** [`Drawable`](#drawable).

### Expands

```rlc
cls<At, Circle C> Expands
```

Draws a circle that grows from nothing to the radius of `C`. `At` is the
path to the field that holds the center. In the example it is the field
`end` of a `Shot`.

**Example:**

```rl
map to_scene:
    Shot -> Lasts<250, Expands<Shot.end, Circle{radius: 20, width: 3, color: orange}>>
```

The orange impact ring grows over a quarter of a second.

| Before | After |
| --- | --- |
| ![Expands before](../../imgs/ui/reference/Expands_before.png) | ![Expands after](../../imgs/ui/reference/Expands_after.png) |

**Satisfies:** [`Drawable`](#drawable).

## Defaults

### to_scene

```rlc
map to_scene -> Drawable:
    for<T> T -> default_scene(T)
    for<T, Int N> T[N] -> Grid<N>
    for<T> Vector<T> -> List<>
    for<T, Int M> BoundedVector<T, M> -> List<>
    for<Int A, Int B> BInt<A, B> -> Field<BInt<A, B>.value>
    for<T> Hidden<T> -> Unseen
    Nothing -> Unseen
    for<T> HiddenInformation<T> -> OwnerOnly<Field<HiddenInformation<T>.value>>
    Int, Float, Bool, String -> Label<Text{}>
```

How each type, or each part, of the game is drawn. You add rules to it, and they
win over the ones here. Rules for a part of the game win over rules for a type.

**Example:**

```rl
map to_scene:
    Game -> Column<Field<Game.turn>, Field<Game.board>>
    Game.turn -> Label<Text{prefix: "Turn "}>
```

Label the turn above the board.

| Before | After |
| --- | --- |
| ![to_scene before](../../imgs/ui/reference/to_scene_before.png) | ![to_scene after](../../imgs/ui/reference/to_scene_after.png) |

### scene_element

```rlc
map scene_element:
    for<T, Int N> T[N] -> T
    for<T, Int N> BoundedVector<T, N> -> T
    for<T> Vector<T> -> T
```

The type of the elements of a list. If you wrote a list class of your own, with
the methods `get` and `size`, add a rule for it, so that `List` and the others
can show it.

List the health of each unit vertically.

| Before | After |
| --- | --- |
| ![scene_element before](../../imgs/ui/reference/scene_element_before.png) | ![scene_element after](../../imgs/ui/reference/scene_element_after.png) |

### Functions

```rlc
fun shown_field_count(type T) -> Int
```

Returns how many fields of a class are shown. The first field of a game says
where its action waits, and is not one of them.

```rlc
fun default_scene(type T) -> type
```

Returns the widget for a type without a rule: the name for an enum, what it
holds now for a type such as `Unit | Door`, the field of a class that has only
one, and all of the fields with their names for the other classes.

```rlc
fun untitled_scalar(type V, type C) -> Bool
```

An unnamed scalar keeps its label but omits the title added by Fields.
An unnamed class still controls the names of its own children.

```rlc
fun value_widget(type V, type C) -> type
```
