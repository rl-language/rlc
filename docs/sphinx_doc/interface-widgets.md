# All the widgets

A widget is what goes on the right side of a rule. If you haven't written an
interface yet, start with [](game-interfaces.md).

Every picture comes from the code beside it. They all show a small game with
these values:

```rl
    frm number = 7
    frm mark : BInt<0, 3>              # 1
    frm color = Color3::green
    frm story = "The wind is strong today, so the ships stay in the harbor."s
    frm player : Player                # score 12, coins 3
    frm board : BInt<0, 3>[4][2]       # two rows of four
    frm hand : BInt<0, 3>[6]
    frm tokens : Token[2]              # each has x, y and owner
```

RLC checks what you put inside a widget:

| Inside | You can put |
| --- | --- |
| `Column`, `Row`, `Framed`, `When` and the others | widgets |
| `Grid`, `List`, `Scatter`, `Placed`, `PlacedAt` | a widget for the elements |
| `Button`, `WithEvents`, `FirstLegal` | `OnClick`, `OnRightClick`, `OnHover` or `FirstLegal` |
| `OnClick<action, ...>` | values: a position such as `I`, `Constant`, `Selected`, `Get`, `Add` or `Call` |

Anything else is an error at your rule. `Circle` is only the shape that `Ring` draws,
so `Column<Circle>` gives:

```text
error: Circle is not a Drawable, so it cannot be an argument of Column
```

`Mark` is a square that shows nothing, X or O. The functions in the examples, such as
`double`, are [at the end](#functions-of-the-examples).

## Values

| Widget | Picture | What it does |
| --- | --- | --- |
| `Field<Game.number>` | ![7](imgs/ui/w_field.png) | one field |
| `Field<Game.number, Label<Text{prefix: "Turn "}>>` | ![Turn 7](imgs/ui/w_label.png) | a text, with something before or after it (`prefix`, `suffix`). use `Computed<Board::current_player, Label<Text{}>>` to show a method result |
| `Field<Game.color, EnumLabel>` | ![green](imgs/ui/w_enum.png) | the name of an enum value |
| `Square<Style{text: "X", color: red}>` | ![A red square with X](imgs/ui/w_square.png) | a colored square with a text, always the same |
| `Field<Game.mark, Mark>` | ![A red square with X](imgs/ui/w_switch.png) | one of the widgets of a `Switch`, chosen by a number. `Mark` is a `Switch` with three squares |
| `Field<Game.player, Fields<>>` | ![Score and coins](imgs/ui/w_fields.png) | every field, after its name |
| `Field<Game.player, Unnamed>` | ![The score and the coins, without names](imgs/ui/w_unnamed.png) | every field, without its name |
| `Field<Game.player, NamedFields<Player.coins>>` | ![Coins only](imgs/ui/w_named.png) | only the fields in the list |
| `Field<Game.story, Paragraph<220>>` | ![A text on three lines](imgs/ui/w_paragraph.png) | a text that goes to a new line after that many pixels |
| `Caption<"Hello">` | ![Hello](imgs/ui/w_caption.png) | always the same text |
| `Computed<double, Label<Text{}>>` | ![14](imgs/ui/w_computed.png) | what a function returns |

## Several things

| Widget | Picture | What it does |
| --- | --- | --- |
| `Row<Caption<"left">, Caption<"right">>` | ![left right](imgs/ui/w_row.png) | side by side |
| `Column<Caption<"over">, Caption<"under">>` | ![over, under](imgs/ui/w_column.png) | one under the other |
| `Layers<Filled<Rectangle{width: 90, height: 40, color: yellow}>, Caption<"above">>` | ![A text on yellow](imgs/ui/w_layers.png) | one on top of the other, the first at the bottom |
| `Field<Game.hand, Grid<3, Mark>>` | ![Two rows of three](imgs/ui/w_grid.png) | a list in rows of 3 |
| `Field<Game.board, Grid2D>` | ![Two rows of four numbers](imgs/ui/w_grid2d.png) | an array of rows. Its cells follow their own rule |
| `WithSizes<Sizes{square: 32, font: 20}, Field<Game.hand, List<Mark>>>` | ![Six squares, one under the other](imgs/ui/w_list.png) | a list, one under the other |
| `WithSizes<Sizes{square: 32, font: 20}, Wrap<130, Field<Game.hand, List<Mark>>>>` | ![Six squares on two lines](imgs/ui/w_wrap.png) | side by side, with a new line after that many pixels |

## Things at a position

These take no room of their own, so put them in `Layers`, over a board or a
picture.

| Widget | Picture | What it does |
| --- | --- | --- |
| `Layers<Filled<Rectangle{width: 274, height: 134, color: yellow}>, Field<Game.tokens, Scatter<Token.x, Token.y, Field<Token.owner, Mark>>>>` | ![Two pieces on squares](imgs/ui/w_scatter.png) | each element on the square given by two of its fields |
| `Layers<Filled<Rectangle{width: 130, height: 50, color: yellow}>, Field<Game.tokens, PlacedAt<token_at, Ring<Circle{radius: 12, color: red}>>>>` | ![Two red discs](imgs/ui/w_placed.png) | each element at the pixel that a function returns. `Placed` takes two functions, for x and y |
| `Layers<Filled<Rectangle{width: 200, height: 50, color: yellow}>, ActionSpotsAt<GameSail, place_at, Ring<Circle{radius: 12, width: 4, color: orange}>>>` | ![Four orange circles, with a gap](imgs/ui/w_spots.png) | a target for each legal value of an action. `ActionSpots` takes two functions |

## Shapes and pictures

| Widget | Picture | What it does |
| --- | --- | --- |
| `Picture<"ship_0.png", 40, 40>` | ![A ship](imgs/ui/w_picture.png) | a file, at that width and height |
| `Field<Game.mark, PictureOf<"ship_{}.png", 40, 40>>` | ![Another ship](imgs/ui/w_picture_of.png) | the file whose name has the value in place of `{}` |
| `Ring<Circle{radius: 20, width: 4, color: orange}>` | ![An orange circle](imgs/ui/w_ring.png) | a circle. Without `width` it is filled |
| `Disc<radius, Circle{color: yellow}, Field<Game.number>>` | ![7 on a yellow disc](imgs/ui/w_disc.png) | a circle around something. A function gives its radius |
| `Filled<Rectangle{width: 90, height: 40, color: green}>` | ![A green rectangle](imgs/ui/w_filled.png) | a rectangle |
| `Layers<Filled<Rectangle{width: 60, height: 54, color: yellow}>, Polygon<corners, Stroke{color: blue}>>` | ![A blue triangle](imgs/ui/w_polygon.png) | a shape whose corners a function returns |

## Looks

| Widget | Picture | What it does |
| --- | --- | --- |
| `Titled<"Coins: ", Field<Game.number>>` | ![Coins: 7](imgs/ui/w_titled.png) | a text before something |
| `Boxed<Area{padding: 10, radius: 8, color: yellow}, Field<Game.number>>` | ![7 in a yellow box](imgs/ui/w_boxed.png) | a box around something. `Area` also has `width`, `height`, `border` and `centered` |
| `Boxed<Area{padding: 14, radius: 14, color: orange, fade: red, shadow: 4}, Field<Game.number>>` | ![7 in a box that goes from orange to red, with a shadow](imgs/ui/w_depth.png) | a second color at the bottom, and a shadow. `Rectangle` has them too |
| `Centered<Row<Ring<Circle{radius: 24, color: orange}>, Field<Game.number>>>` | ![A large disc, and a 7 at the middle of its height](imgs/ui/w_centered.png) | the widgets of a `Row` at the middle of its height, or those of a `Column` at the middle of its width |
| `WithSizes<Sizes{font: 44, weight: bold}, Field<Game.number>>` | ![A large 7](imgs/ui/w_style.png) | other sizes, font or color |
| `Tinted<warm, Row<Ring<Circle{radius: 12, color: tint}>, WithSizes<Sizes{color: tint}, Field<Game.number>>>>` | ![A 7 beside a disc, both red](imgs/ui/w_tinted.png) | gives the color `tint` inside. A function returns it, as an `Rgb` or a `Palette` |
| `Framed<Field<Game.number>>` | ![7 on a button](imgs/ui/w_framed.png) | the background of a button |
| `WithButtons<Buttons{color: orange, fade: yellow, radius: 14, shadow: 4, padding: 12}, Framed<Field<Game.number>>>` | ![7 on a round button with a shadow](imgs/ui/w_buttons.png) | changes how the buttons inside look |

## Buttons

| Widget | Picture | What it does |
| --- | --- | --- |
| `Button<"Pass", OnClick<GameWait>>` | ![Pass](imgs/ui/w_button.png) | a button with your text |
| `ActionButtons<GamePaint>` | ![Three colors, the first one pale](imgs/ui/w_action_buttons.png) | a button for each action and value. What is not legal is pale |
| `LegalButtons<GamePaint>` | ![Two colors](imgs/ui/w_legal_buttons.png) | only the legal ones |

## Only sometimes

| Widget | Picture | What it does |
| --- | --- | --- |
| `When<is_big, Caption<"big">, Caption<"small">>` | ![big](imgs/ui/w_when.png) | the first if a function returns true, or else the second |

These have no picture here:

| Widget | What it does |
| --- | --- |
| `OwnerOnly<mine, others>` | shows `mine` to the owner of a value and `others` to everyone else. See [the recipe](game-interfaces.md#hide-what-others-must-not-see) |
| `ComputedFor<function, widget, arguments...>` | a `Computed` with arguments, such as what is selected |
| `Tooltip<"name", widget>` | a box beside the mouse. See [the recipe](game-interfaces.md#show-details-under-the-mouse) |
| `WithTooltip<widget, tip>` | the first, and the second beside the mouse while it rests on the first. See [the recipe](game-interfaces.md#show-details-under-the-mouse) |
| `Scaled<300, widget>` | the widget three times as large. 50 is half as large |
| `Viewport<View{width: 600, height: 400}, widget>` | a window onto a larger widget, to zoom and move around in. See [the recipe](game-interfaces.md#zoom-in-on-a-map) |
| `Glides<300, widget>` | moves the elements of a `Scatter`, `Placed` or `PlacedAt` to their new places in 300 milliseconds. See [the recipe](game-interfaces.md#move-pieces-smoothly) |
| `Unmarked<widget>` | leaves out the green borders, for when nearly everything can be clicked |
| `InputBlocking<widget>` | keeps clicks, tooltips and the wheel from what is behind it. See [the recipe](game-interfaces.md#open-a-panel-over-the-board) |
| `CurrentValue` | what a variable of several types, such as `Unit \| Door`, holds now, with the rule of that type. It shows nothing for `Nothing` |
| `Unseen` | nothing at all. `Boxed<Area{width: 60, height: 60}, Unseen>` is an empty place that can be clicked |

## Animations

These go in what an [`Animation`](game-interfaces.md#animate-a-move) shows.
`"start"`, `"end"` and `"at"` are fields of the value, with an `x` and a `y`.

| Widget | What it does |
| --- | --- |
| `Lasts<400, widget>` | shows it for 400 milliseconds. Everything in an animation must be in a `Lasts` |
| `Delayed<400, widget>` | starts 400 milliseconds later |
| `Travels<Shot.start, Shot.end, widget>` | goes in a straight line |
| `Rises<Points.at, 30, widget>` | goes up by 30 pixels, like a number of points |
| `Expands<Points.at, Circle{radius: 20, color: red}>` | a circle that grows |
| `Follows<function, widget>` | goes where a function says, for the value and a progress from 0 to 1000 |

## Without a rule

| Type | What you see |
| --- | --- |
| `Int`, `Float`, `Bool`, `String`, `BInt` | its text |
| an enum | the name of its value |
| a class | all of its fields |
| an array | its elements in one row |
| `Vector`, `BoundedVector` | its elements, one under the other |
| `HiddenInformation` | its value, only for its owner |
| `Hidden` | nothing |

A class of yours that holds a list needs a rule to look like one. For a class
`Deck` with methods `get` and `size`, write
`map scene_element: for<T> Deck<T> -> T`.

## Colors

`Colors` in `map to_theme` has `background`, `text` and `button`, and the borders:
`active` for what can be clicked, `secondary` for the right button, `hover` for
what is under the mouse, and `selected`. What you leave out keeps its usual
color.

A color is a name such as `red`, or `Rgb{r: 47, g: 56, b: 73}`. In a function, write
`Palette::red` or `rgb(47, 56, 73)`. `tint` is the color of the `Tinted` around the
widget.

To see what is behind a color, write how much of it you see, from 0 to 100:
`Rgb{r: 0, g: 0, b: 0, transparency: 60}`, or `rgb(0, 0, 0, 60)` in a function.

## Fonts

`WithSizes<Sizes{font_name: "fonts/map.ttf", font: 32}, widget>` uses a font file from the
folder of the pictures. `font_name` can also list fonts of the computer, as
`"Georgia, serif"`. The first one found is used.

## Functions of the examples

<!-- code widgets_functions -->
```rl
using Mark = Switch<
    Square<Style{}>,
    Square<Style{text: "X", color: red}>,
    Square<Style{text: "O", color: orange}>
>

cls Pixel:
    Int x
    Int y

fun pixel(Int x, Int y) -> Pixel:
    let result : Pixel
    result.x = x
    result.y = y
    return result

fun double(Game game) -> Int:
    return game.number * 2

fun is_big(Game game) -> Bool:
    return game.number > 5

fun radius(Game game) -> Int:
    return game.number * 4

fun warm(Game game) -> Rgb:
    return rgb(20 * game.number + 60, 60, 60)

fun corners(Game game) -> Vector<Pixel>:
    let points : Vector<Pixel>
    points.append(pixel(30, 4))
    points.append(pixel(56, 50))
    points.append(pixel(4, 50))
    return points

fun token_at(Game game, Int token) -> Pixel:
    return pixel(30 + token * 60, 24)

fun place_at(Game game, Int place) -> Pixel:
    return pixel(20 + place * 40, 24)

map argument:
    GamePaint.color -> OwnValue
```
