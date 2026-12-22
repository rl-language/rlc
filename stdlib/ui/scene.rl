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

# Sizes for the widgets of a part of the scene. Backends that draw pictures
# read them as pixels, backends that draw characters ignore them. The sizes
# left out keep those of the theme, as in Sizes{cell: 22, gap: 0}.
cls Sizes:
    Size cell
    Size font
    Size gap

# ---- showing one value

# The text of a label: the shown value, or the result of calling its method
# named method when it is not empty, between prefix and suffix.
cls Text:
    StringLiteral prefix
    StringLiteral method
    StringLiteral suffix

cls<Text T> Label:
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

# ---- layout

# children stacked vertically, each showing the whole value
cls<Kinds...> Column:
    Kinds children...

# children side by side, each showing the whole value
cls<Kinds...> Row:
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

# ---- decoration

# a text before the child, as in Titled<"turn ", Field<"turn">>
cls<StringLiteral Title, K> Titled:
    K child

# the child with other sizes
cls<Sizes S, K> Style:
    K child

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
    for<T> Hidden<T> -> Field<"value">
    for<T> HiddenInformation<T> -> Field<"value">
    Int, Float, Bool, String -> Label<Text{}>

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

cls<Handlers...> Events:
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

# As ActionButtons, showing only the buttons whose action is legal now, for
# actions with many values of which few are legal at a time.
cls<Actions...> LegalButtons:
    Actions items...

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

# A matrix is an outer array of rows. Keep both simulation steps so
# row-level events and cell paths work just as in two explicit grids.
cls Grid2D:
    Bool unused

fun<T, Int Columns, Int Rows> matrix_layout(T[Columns][Rows] matrix) -> Grid<1, Grid<Columns>>:
    let layout : Grid<1, Grid<Columns>>
    return layout
