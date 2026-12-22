# scene.rl

## Class Rgb

### Fields
- `Int r`
- `Int g`
- `Int b`

## Class Sizes

```text
 Sizes for the widgets of a part of the scene. Backends that draw pictures
 read them as pixels, backends that draw characters ignore them. The sizes
 left out keep those of the theme, as in Sizes{cell: 22, gap: 0}.
```

### Fields
- `Size cell`
- `Size font`
- `Size gap`

## Class Text

```text
 ---- showing one value
 The text of a label: the shown value, or the result of calling its method
 named method when it is not empty, between prefix and suffix.
```

### Fields
- `StringLiteral prefix`
- `StringLiteral method`
- `StringLiteral suffix`

## Class Label

### Fields
- `Bool unused`

## Class EnumLabel

```text
 the name of the member of an enum
```

### Fields
- `Bool unused`

## Class Face

```text
 what a cell shows for one value of what it shows
```

### Fields
- `StringLiteral text`
- `Color color`

## Class Cell

```text
 A square showing one of the faces for each value of a bounded integer or an
 enum: the first face for the smallest value. Count is deduced from the
 faces, as in Cell<[Face{}, Face{text: "X"}]>.
```

### Fields
- `Bool unused`

## Class Field

```text
 ---- parts of the value
 The field Name of the value, shown with the kind of its type, or with the
 kind given after the name, as in Field<"turn", Label<Text{prefix: "turn "}>>.
```

### Fields
- `Kinds... children`

## Class NamedFields

```text
 The fields Names of the value, in that order, each after its name and
 shown with the kind of its type, as in NamedFields<["turn", "score"]>.
```

### Fields
- `Bool unused`

## Class Fields

```text
 every field of the value, each after its name and shown with the kind of
 its type: Kinds are those kinds, in the order of the fields
```

### Fields
- `Kinds... children`

## Class Column

```text
 ---- layout
 children stacked vertically, each showing the whole value
```

### Fields
- `Kinds... children`

## Class Row

```text
 children side by side, each showing the whole value
```

### Fields
- `Kinds... children`

## Class Layers

```text
 children drawn over each other at the same place, the first at the bottom
```

### Fields
- `Kinds... children`

## Class Grid

```text
 the elements of an array in rows of Columns elements, each shown with
 the kind of its type, or with the kind given after Columns, as in
 Grid<3, Mark>
```

### Fields
- `Kinds... children`

## Class List

```text
 the elements of a vector or an array stacked vertically, each shown with
 the kind of its type, or with the kind given, as in List<Label<Text{}>>
```

### Fields
- `Kinds... children`

## Class Scatter

```text
 the elements of a vector or an array, each drawn on the square of a grid
 at the column and row its fields X and Y hold, so that over a Grid in
 Layers they appear on the squares of the grid. As in Grid, a kind given
 after Y replaces the kind of the type of the elements.
```

### Fields
- `Kinds... children`

## Class Titled

```text
 ---- decoration
 a text before the child, as in Titled<"turn ", Field<"turn">>
```

### Fields
- `K child`

## Class Style

```text
 the child with other sizes
```

### Fields
- `K child`

## Class PathIndex

```text
 ---- input
 A collection supplies integer bindings to its descendants. One index is
 the flat position, two on a Grid are column and row respectively.
 A subscript captured in a path pattern is the flat simulation index.
 Its position counts enclosing collections, independently of UI bindings.
```

### Fields
- `Bool unused`

## Class PathField

```text
 A field step of a path, as path_steps gives it.
```

### Fields
- `Bool unused`

## Class Index

### Fields
- `Bool unused`

## Class OnClick

### Fields
- `Args... args`

## Class OnRightClick

### Fields
- `Args... args`

## Class Events

### Fields
- `Handlers... handlers`

## Class Callback

```text
 An exported function taking the game followed by Int arguments.
```

### Fields
- `Bool unused`

## Class Button

### Fields
- `Handlers... handlers`

## Class WithEvents

```text
 Inline handlers for a particular occurrence of a widget.
```

### Fields
- `K child`
- `Handlers... handlers`

## Class Constant

```text
 Integer expressions in positional event arguments.
```

### Fields
- `Bool unused`

## Class Add

### Fields
- `L left`
- `R right`

## Class Get

```text
 The collection element corresponding to I, even inside a child widget.
```

### Fields
- `I index`

## Class Select

```text
 A click that selects instead of acting on the game: OnClick<Select<Name>,
 I> stores the value of I under Name in the state of the interface, and
 the widget is drawn as selected while it holds that value. Clicking it
 again clears the selection. Selected<Name> passes the value to an action,
 as in OnRightClick<GameShoot, Selected<"unit">, I>, which is not legal
 while nothing is selected.
```

### Fields
- `Bool unused`

## Class Selected

### Fields
- `Bool unused`

## Class Call

```text
 What the exported function F returns for the game and the arguments, as
 in OnClick<GamePlaceBlip, Call<spawn_index, X, Y>>. F takes the game
 followed by Int arguments and returns an Int. The click is not legal when
 the precondition of F does not hold, or when the action rejects the
 result, as a BInt does with a number out of its bounds.
```

### Fields
- `Args... args`

## Class ActionButtons

```text
 ---- buttons made from actions
 A row of buttons for Actions, titled after them: ActionButtons<GameEndMove>
 is a button "End move". The rules of input tell where the arguments of an
 action come from. One of them can be a choice between values, which makes
 a button for each value: with an enum argument, ActionButtons<GameTurn>
 makes the buttons "Turn left", "Turn right" and so on.
```

### Fields
- `Actions... items`

## Class LegalButtons

```text
 As ActionButtons, showing only the buttons whose action is legal now, for
 actions with many values of which few are legal at a time.
```

### Fields
- `Actions... items`

## Class Values

```text
 A button for each value of an argument, titled with the names of the
 members of an enum, "no" and "yes" for a Bool, or the numbers of a BInt.
```

### Fields
- `Bool unused`

## Class Choice

```text
 As Values, titled with Names, one for each value from the smallest, as in
 Choice<["left", "right"]> for a BInt<0, 2>.
```

### Fields
- `Bool unused`

## Class ClickTarget

### Fields
- `Bool unused`

## Class PassiveWidget

### Fields
- `Bool unused`

## Class Grid2D

```text
 A matrix is an outer array of rows. Keep both simulation steps so
 row-level events and cell paths work just as in two explicit grids.
```

### Fields
- `Bool unused`

## Free Functions

- **Function**: `is_internal(StringLiteral name) -> Bool`

```text
 ---- helpers for backends
 the frame of an action keeps where it resumes in a field the scene does
 not show, as to_observation_tensor does
```

- **Function**: `has_field<R>(R value, StringLiteral wanted) -> Bool`
- **Function**: `matrix_layout<T, Columns : Int, Rows : Int>(T[Columns][Rows] matrix) -> Grid<1, Grid<Columns>>`

## Enums

## Enum Palette

```text
 ---- colors
```

 - `none`
- `red`
- `green`
- `blue`
- `yellow`
- `orange`
- `purple`
- `black`
- `white`
- `gray`

## Enum Inherit

```text
 ---- sizes
 a size, or the size of the theme
```

 - `theme`
