# Describes how the state of a game is shown, independently of the library
# that draws it.
#
# The scene of a game is a tree of kinds: types whose template arguments
# configure what is drawn. Each type of the game is shown by the kind the
# to_scene rules give it, so the whole scene of a game is itself a type,
# which static_print(to_scene(Game)) shows. A program changes how a type is
# shown by adding rules:
#
#     using Mark = Cell<[Face{}, Face{text: "X", color: red}, Face{text: "O", color: blue}]>
#     using Turn = Label<Text{prefix: "player ", method: "current_player"}>
#
#     map to_scene:
#         BInt<0, 3> -> Mark
#         BInt<0, 3>[9] -> Grid<3>
#         Board -> Column<Turn, Field<"slots">>
#
# The most specific rule wins, so these replace the defaults below for the
# types they name. A backend, ui.python_classes for pygame or
# ui.javascript_classes for a browser canvas, turns the scene into classes
# that draw it: each frame the root receives the game, and every container
# hands each child its part of it.

import string
import bounded_arg
import collections.vector
import machine_learning

# ---- colors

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

cls Rgb:
    Int r
    Int g
    Int b

# Palette::none keeps the color of the theme
using Color = Palette | Rgb

# ---- sizes

# a size, or the size of the theme
enum Inherit:
    theme

using Size = Inherit | Int

# the thickness of a text, or that of the theme
enum Weight:
    theme
    regular
    bold

# Sizes and font for the widgets of a part of the scene. Backends that draw
# pictures read the sizes as pixels, backends that draw characters ignore
# them. What is left out is that of the theme, as in
# Sizes{cell: 22, gap: 0}. face is a font file, read from where the pictures
# are, as "fonts/map.ttf", or the names of fonts of the computer, as
# "Georgia, serif", of which the first there is taken. color is that of the
# texts.
cls Sizes:
    Size cell
    Size font
    Size gap
    StringLiteral face
    Weight weight
    Color color

# The colors of the whole interface: behind it, of its texts, of buttons and
# cells, and of the marks of a widget that a click can act on, that a right
# click can, under the mouse, and selected. What is left out is that of the
# theme.
cls Colors:
    Color background
    Color text
    Color button
    Color active
    Color secondary
    Color hover
    Color selected

cls<Colors C> Theme:
    Bool unused

# The theme of a game, by its type:
#
#     map to_theme:
#         Game -> Theme<Colors{background: black, text: white}>
map to_theme:
    for<T> T -> Theme<Colors{}>

# ---- showing one value

# The text of a label: the shown value, or the result of calling its method
# named method when it is not empty, between prefix and suffix.
cls Text:
    StringLiteral prefix
    StringLiteral method
    StringLiteral suffix

cls<Text T> Label:
    Bool unused

# the shown text, continuing on another line after Width pixels
cls<Int Width> Paragraph:
    Bool unused

# the name of the member of an enum
cls EnumLabel:
    Bool unused

# what a cell shows for one value of what it shows
cls Face:
    StringLiteral text
    Color color

# A square showing one of the faces for each value of a bounded integer or an
# enum: the first face for the smallest value. Count is deduced from the
# faces, as in Cell<[Face{}, Face{text: "X"}]>.
cls<Int Count, Face[Count] Faces> Cell:
    Bool unused

# a fixed text
cls<StringLiteral Title> Caption:
    Bool unused

# nothing, which takes no space and leaves no gap in a Column or a Row
cls Unseen:
    Bool unused

# ---- shapes and pictures

# A circle of a radius in pixels, drawn with a line width pixels wide, or
# filled when width is 0.
cls Circle:
    Int radius
    Int width
    Color color

# a circle, as in Ring<Circle{radius: 20, width: 4, color: orange}>
cls<Circle C> Ring:
    Bool unused

# A size in pixels. Without a color it has that of the cells of the theme.
cls Rectangle:
    Int width
    Int height
    Color color

# A rectangle filled with its color, as a table under the other Layers:
# Filled<Rectangle{width: 880, height: 600, color: green}>.
cls<Rectangle R> Filled:
    Bool unused

# The picture in File scaled to Width by Height pixels. The renderer is told
# in which directory the files are. A file that is missing is drawn as a box
# with its name.
cls<StringLiteral File, Int Width, Int Height> Picture:
    Bool unused

# The picture whose file has the shown value in place of {} in Pattern, as in
# PictureOf<"cards/{}.png", 120, 190>: a number, a text, or the name of the
# member of an enum.
cls<StringLiteral Pattern, Int Width, Int Height> PictureOf:
    Bool unused

# ---- parts of the value

# The field Name of the value, shown with the kind of its type, or with the
# kind given after the name, as in Field<"turn", Label<Text{prefix: "turn "}>>.
cls<StringLiteral Name, Kinds...> Field:
    Kinds children...

# The fields Names of the value, in that order, each after its name and
# shown with the kind of its type, as in NamedFields<["turn", "score"]>.
cls<Int Count, StringLiteral[Count] Names> NamedFields:
    Bool unused

# every field of the value, each after its name and shown with the kind of
# its type: Kinds are those kinds, in the order of the fields
cls<Kinds...> Fields:
    Kinds children...

# ---- showing part of the time, and to one player
#
# The function F of these kinds is one of the interface file, or of the
# game, that takes the shown value or the whole game. It can take the viewer
# after it, as an Int: the player who looks, -1 for someone who only sees
# what everyone knows, or -2 for someone who sees everything. So can the
# functions that give a pixel, after their other arguments.

# K while F returns true, and otherwise the kind after it, or nothing, as in
# When<is_over, Label<Text{method: "winner"}>>.
cls<Function F, K, Otherwise...> When:
    K child
    Otherwise otherwise...

# K showing what F returns, as in Computed<cards_left, Label<Text{}>>. There
# is nothing while the precondition of F does not hold.
cls<Function F, K> Computed:
    K child

# K showing what F returns for the game and Args, which are arguments of a
# click, as Selected<Name>. F takes the game followed by Ints. There is
# nothing while nothing is selected, or while the precondition of F does not
# hold, so this is a card of the selected unit:
#
#     ComputedFor<unit_card, Card, Selected<"unit">>
cls<Function F, K, Args...> ComputedFor:
    K child
    Args args...

# The circle C with K at its center. Its radius in pixels is what F returns
# instead of that of C, as in
#
#     Disc<base_radius, Circle{color: blue}, Label<Text{method: "wounds"}>>
#
# As a Computed, it is not shown while the precondition of F does not hold.
cls<Function F, Circle C, K> Disc:
    K child

# how a shape is drawn: with a line width pixels wide, or filled when it is 0
cls Stroke:
    Int width
    Color color

# The shape whose corners F returns, drawn as S says. F returns a Vector or an array of any
# class with Int or BInt fields x and y, in the order of the border. They are
# pixels from the top left corner of what holds the shape, which takes no
# space there, or from its place in a PlacedAt:
#
#     Layers<Table, Computed<lakes, PlacedAt<lake_at, Polygon<shore, Stroke{color: blue}>>>>
#
# As a Computed, it is not shown while the precondition of F does not hold.
cls<Function F, Stroke S> Polygon:
    Bool unused

# K, only to the player in the field owner of the shown value, or to
# everyone when that is -1. The others see the kind after K, or nothing. This
# is how a HiddenInformation is shown.
cls<K, Otherwise...> OwnerOnly:
    K child
    Otherwise otherwise...

# ---- layout

# children stacked vertically, each showing the whole value
cls<Kinds...> Column:
    Kinds children...

# children side by side, each showing the whole value
cls<Kinds...> Row:
    Kinds children...

# Children side by side in lines of at most Width pixels, each showing the
# whole value. The elements of a List and the buttons of ActionButtons, of
# LegalButtons or of a Row of buttons continue on the next line, as in
# Wrap<300, LegalButtons<GameWait, GameSail>>. Other children stay whole.
cls<Int Width, Kinds...> Wrap:
    Kinds children...

# children drawn over each other at the same place, the first at the bottom
cls<Kinds...> Layers:
    Kinds children...

# the elements of an array in rows of Columns elements, each shown with
# the kind of its type, or with the kind given after Columns, as in
# Grid<3, Mark>
cls<Int Columns, Kinds...> Grid:
    Kinds children...

# the elements of a vector or an array stacked vertically, each shown with
# the kind of its type, or with the kind given, as in List<Label<Text{}>>
cls<Kinds...> List:
    Kinds children...

# the elements of a vector or an array, each drawn on the square of a grid
# at the column and row its fields X and Y hold, so that over a Grid in
# Layers they appear on the squares of the grid. As in Grid, a kind given
# after Y replaces the kind of the type of the elements.
cls<StringLiteral X, StringLiteral Y, Kinds...> Scatter:
    Kinds children...

# The elements of a vector or an array, each centered at the pixel that the
# functions X and Y give, from the game and the position of the element in
# the collection. As a Scatter it takes no space, so that it lies over a
# picture in Layers. Elements at the same pixel are put side by side, and an
# element is not shown while the precondition of X or Y does not hold.
cls<Function X, Function Y, Kinds...> Placed:
    Kinds children...

# Placed with a single function F, which returns any class with Int or BInt
# fields x and y.
cls<Function F, Kinds...> PlacedAt:
    Kinds children...

# Before the kind of a Placed or a PlacedAt, draws the elements at the same
# pixel over each other, as in Placed<x, y, StackAtPoint, Token>.
cls StackAtPoint:
    Bool unused

# Before the kind of a Placed or a PlacedAt, gives its functions the index
# of each enclosing collection too, outermost first. In
# PlacedAt<model_at, EveryIndex, Token> on the models of the units of a game,
# model_at takes the game, the number of the unit and that of the model.
cls EveryIndex:
    Bool unused

# ---- decoration

# a text before the child, as in Titled<"turn ", Field<"turn">>
cls<StringLiteral Title, K> Titled:
    K child

# A rectangle around a child: padding pixels away from it, at least width by
# height, with round corners of the given radius. Without a color it is only
# the space, and without a border it has no line around. The child is at the
# top left corner, or in the middle when centered.
cls Area:
    Int width
    Int height
    Int padding
    Int radius
    Color color
    Color border
    Bool centered

# a child in a rectangle, as in Boxed<Area{width: 300, padding: 8}, K>
cls<Area A, K> Boxed:
    K child

# the child with other sizes
cls<Sizes S, K> Style:
    K child

# The child on the background of a button, to click something else than a
# Button: WithEvents<Framed<Computed<weapon, Label<Text{}>>>, OnClick<GameUse>>.
cls<K> Framed:
    K child

# The child without the marks of what can be clicked now, for a scene where
# that is nearly everything. What is selected and what is under the mouse are
# still marked.
cls<K> Unmarked:
    K child

# The child beside the mouse and over everything else, while the mouse rests on
# a widget that has OnHover<Select<Name>, ...>. It takes no space and no clicks.
# A card of the unit under the mouse is:
#
#     Tooltip<"looked", ComputedFor<unit_card, Card, Selected<"looked">>>
cls<StringLiteral Name, K> Tooltip:
    K child

# ---- animations

# Something that plays while the game goes on. When Action is about to be
# applied, F receives the game, which has not changed yet, and the action, and
# returns what to show: a value, or a vector or an array of them, which all
# play at once. F can have a precondition, and plays nothing while it does not
# hold.
#
# Each value is shown with the kind of its type, over what comes before in the
# Layers that hold the Animation, whose top left corner is where the pixels of
# the value are counted from. The game never waits for it, and clicks go
# through it. A shot that ends in an explosion is:
#
#     cls Pixel:
#         Int x
#         Int y
#
#     cls Shot:
#         Pixel start
#         Pixel end
#
#     fun shots(Game game, GameShoot action) -> Vector<Shot> { ... }
#
#     map to_scene:
#         Game -> Layers<Table, Animation<GameShoot, shots>>
#         Shot -> Layers<
#             Lasts<400, Travels<"start", "end", Ring<Circle{radius: 4, color: yellow}>>>,
#             Delayed<400, Lasts<250, Expands<"end", Circle{radius: 20, width: 3, color: orange}>>>
#         >
cls<Action, Function F> Animation:
    Action action

# What F returns, as the values to show.
map animated_value:
    for<T> T -> T
    for<T> Vector<T> -> T
    for<T, Int N> T[N] -> T
    for<T, Int N> BoundedVector<T, N> -> T

# K for that many milliseconds from the start of the animation, during which
# the progress of what is inside goes from 0 to 1000. An animation is over when
# nothing in it lasts any more, and what is not in a Lasts is not shown.
cls<Int Milliseconds, K> Lasts:
    K child

# K that many milliseconds later
cls<Int Milliseconds, K> Delayed:
    K child

# K centered on the straight line between the pixels in two fields of the
# value, of a class with Int fields x and y, and moving along it
cls<StringLiteral Start, StringLiteral End, K> Travels:
    K child

# K centered at the pixel in a field of the value, and moving up by Pixels, as a
# number of points does
cls<StringLiteral At, Int Pixels, K> Rises:
    K child

# K centered at the pixel that F returns for the value and the progress, from 0
# to 1000, which can follow any path
cls<Function F, K> Follows:
    K child

# a circle around the pixel in a field of the value, which grows from nothing
# to the radius of C
cls<StringLiteral At, Circle C> Expands:
    Bool unused

# ---- defaults

# the kind of a type no rule names: the name of the member for enums, the
# fields otherwise
fun default_scene(type T) -> type:
    if is_enumeration(T):
        return EnumLabel
    return Fields<to_scene(field_types(T))...>

map to_scene:
    for<T> T -> default_scene(T)
    for<T, Int N> T[N] -> Grid<N>
    for<T> Vector<T> -> List<>
    for<T, Int M> BoundedVector<T, M> -> List<>
    for<Int A, Int B> BInt<A, B> -> Field<"value">
    for<T> Hidden<T> -> Unseen
    for<T> HiddenInformation<T> -> OwnerOnly<Field<"value">>
    Int, Float, Bool, String -> Label<Text{}>

# What the elements of a list are. A game with a list type of its own, which has
# get and size, adds a rule for it.
map scene_element:
    for<T, Int N> T[N] -> T
    for<T, Int N> BoundedVector<T, N> -> T
    for<T> Vector<T> -> T

# ---- helpers for backends

# the frame of an action keeps where it resumes in a field the scene does
# not show, as to_observation_tensor does
fun is_internal(StringLiteral name) -> Bool:
    return s(name) == "resume_index"

fun<R> has_field(R value, StringLiteral wanted) -> Bool:
    for name, f of value:
        if s(name) == s(wanted):
            return true
    return false

# ---- input

# A collection supplies integer bindings to its descendants. One index is
# the flat position, two on a Grid are column and row respectively.
# A subscript captured in a path pattern is the flat simulation index.
# Its position counts enclosing collections, independently of UI bindings.
cls<T, Int N> PathIndex:
    Bool unused

# A field step of a path, as path_steps gives it.
cls<StringLiteral Name> PathField:
    Bool unused

cls<StringLiteral Name> Index:
    Bool unused

cls<Action, Args...> OnClick:
    Args args...

cls<Action, Args...> OnRightClick:
    Args args...

# A Select that is made as soon as the mouse is over the widget, and stays
# until it is over another one, as in OnHover<Select<"looked">, I>.
cls<Action, Args...> OnHover:
    Args args...

cls<Handlers...> Events:
    Handlers handlers...

# Clicks that share a button, of which the first that is legal is made. The
# order is that of the list:
#
#     FirstLegal<OnClick<GameMoveTo, X, Y>, OnClick<GameDeployAt, X, Y>>
cls<Handlers...> FirstLegal:
    Handlers handlers...

# An exported function taking the game followed by Int arguments.
cls<Function F> Callback:
    Bool unused

cls<StringLiteral Title, Handlers...> Button:
    Handlers handlers...

map events:
    for<T> T -> Events<>

# Inline handlers for a particular occurrence of a widget.
cls<K, Handlers...> WithEvents:
    K child
    Handlers handlers...

# Integer expressions in positional event arguments.
cls<Int N> Constant:
    Bool unused

cls<L, R> Add:
    L left
    R right

# The collection element corresponding to I, even inside a child widget.
cls<I, StringLiteral Name> Get:
    I index

# A click that selects instead of acting on the game: OnClick<Select<Name>,
# I> stores the value of I under Name in the state of the interface, and
# the widget is drawn as selected while it holds that value. Clicking it
# again clears the selection. Selected<Name> passes the value to an action,
# as in OnRightClick<GameShoot, Selected<"unit">, I>, which is not legal
# while nothing is selected.
cls<StringLiteral Name> Select:
    Bool unused

cls<StringLiteral Name> Selected:
    Bool unused

# What the exported function F returns for the game and the arguments, as
# in OnClick<GamePlaceBlip, Call<spawn_index, X, Y>>. F takes the game
# followed by Int arguments and returns an Int. The click is not legal when
# the precondition of F does not hold, or when the action rejects the
# result, as a BInt does with a number out of its bounds.
cls<Function F, Args...> Call:
    Args args...

# ---- buttons made from actions

# A row of buttons for Actions, titled after them: ActionButtons<GameEndMove>
# is a button "End move". The rules of input tell where the arguments of an
# action come from. One of them can be a choice between values, which makes
# a button for each value: with an enum argument, ActionButtons<GameTurn>
# makes the buttons "Turn left", "Turn right" and so on.
cls<Actions...> ActionButtons:
    Actions items...

# the buttons of ActionButtons that are legal, without the others
cls<Actions...> LegalButtons:
    Actions items...

# What the button of an action shows instead of its title. The kind shows the
# action, so that Field<"card", ...> shows the argument the button stands
# for.
#
#     map button_face:
#         GameWait -> Caption<"Stay in the harbor">
#         GamePlay -> Field<"card", PictureOf<"cards/{}.png", 120, 190>>
cls ActionTitle:
    Bool unused

map button_face:
    for<T> T -> ActionTitle

# A target for each legal Action, with every value of the arguments that the
# rules of input do not give. Each is centered at the pixel that the
# functions X and Y give from the game and the arguments of the action, as
# Ints, and those at the same pixel are put side by side. K is what a target
# looks like, and what marks it under the mouse. It shows the action, as the
# kinds of button_face do:
#
#     ActionSpots<GameMove, spot_x, spot_y, Ring<Circle{radius: 20, width: 4}>>
cls<Action, Function X, Function Y, K> ActionSpots:
    Action action
    K child

# ActionSpots with a single function F, which returns any class with Int or
# BInt fields x and y.
cls<Action, Function F, K> ActionSpotsAt:
    Action action
    K child

# A button for each value of an argument, titled with the names of the
# members of an enum, "no" and "yes" for a Bool, or the numbers of a BInt.
cls Values:
    Bool unused

# As Values, titled with Names, one for each value from the smallest, as in
# Choice<["left", "right"]> for a BInt<0, 2>.
cls<Int Count, StringLiteral[Count] Names> Choice:
    Bool unused

# Where ActionButtons takes the argument of an action from, by its type or
# by its path in the action: a Values, a Choice, or what OnClick takes.
#
#     map input:
#         UnitId -> Selected<"unit">
#         GameHeal.amount -> Constant<1>
#
# An argument that is a class receives the numbers in its fields, in order. A
# rule for the class gives its only number, as UnitId above, and the fields of
# one without a rule have rules of their own, as GameMove.position.x.
map input:
    for<T> T -> Values

# the click of a button of the action A
map action_click:
    for<A> A -> OnClick<A, input(field_paths(Path<A>))...>

# Simulation events propagate to the first compatible kind on each branch.
map simulation_events:
    for<T> T -> Events<>

cls ClickTarget:
    Bool unused

cls PassiveWidget:
    Bool unused

map behaviours:
    for<K, H...> WithEvents<K, H...> -> behaviours(K)
    for<T> T -> PassiveWidget
    for<StringLiteral Title, Handlers...> Button<Title, Handlers...> -> ClickTarget
    for<Int N, Face[N] Faces> Cell<N, Faces> -> ClickTarget
    for<Circle C> Ring<C> -> ClickTarget
    for<Rectangle R> Filled<R> -> ClickTarget
    for<Function F, Circle C, K> Disc<F, C, K> -> ClickTarget
    for<K> Framed<K> -> ClickTarget
    for<StringLiteral P, Int W, Int H> PictureOf<P, W, H> -> ClickTarget

# A matrix is an outer array of rows. Keep both simulation steps so
# row-level events and cell paths work just as in two explicit grids.
cls Grid2D:
    Bool unused

fun<T, Int Columns, Int Rows> matrix_layout(T[Columns][Rows] matrix) -> Grid<1, Grid<Columns>>:
    let layout : Grid<1, Grid<Columns>>
    return layout
