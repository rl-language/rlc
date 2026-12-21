# Generates a pygame user interface for a game.
#
# The interface is a tree of Python widgets (python/rlc/pygame_ui) that shows
# the state of the game: each frame, the root receives the game and every
# container hands each child its part of it.
#
# Each type of the game is shown by the widget kind that the to_pygame rules
# give it. A kind is a type whose template arguments configure the widget,
# so the whole interface of a game is itself a type, which
# static_print(to_pygame(Game)) shows. A program changes how a type is shown
# by adding rules:
#
#     using Mark = Cell<[Face{}, Face{text: "X", color: red}, Face{text: "O", color: blue}]>
#     using Turn = Label<Text{prefix: "player ", method: "current_player"}>
#
#     map to_pygame:
#         BInt<0, 3> -> Mark
#         BInt<0, 3>[9] -> Grid<3>
#         Board -> Column<Turn, Field<"slots">>
#
# and rlc-pygame game_ui.rl opens the window. The most specific rule wins,
# so these replace the defaults below for the types they name.

import string
import range
import bounded_arg
import collections.vector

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

# ---- widget kinds

# The text of a label: the shown value, or the result of calling its method
# named method when it is not empty, between prefix and suffix.
cls Text:
    StringLiteral prefix
    StringLiteral method
    StringLiteral suffix

cls<Text T> Label:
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

# the elements of an array in rows of Columns elements, each shown with
# the kind of its type, or with the kind given after Columns, as in
# Grid<3, Mark>
cls<Int Columns, Kinds...> Grid:
    Kinds children...

# children drawn over each other at the same place, the first at the bottom
cls<Kinds...> Layers:
    Kinds children...

# the elements of a vector or an array, each drawn on the square of a grid
# at the column and row its fields X and Y hold, so that over a Grid in
# Layers they appear on the squares of the grid. As in Grid, a kind given
# after Y replaces the kind of the type of the elements.
cls<StringLiteral X, StringLiteral Y, Kinds...> Scatter:
    Kinds children...

# a text before the child, as in Titled<"turn ", Field<"turn">>
cls<StringLiteral Title, K> Titled:
    K child

# a size in pixels, or the size of the theme
enum Inherit:
    theme

using Size = Inherit | Int

# sizes for the widgets of the child; the sizes left out keep those of the
# theme, as in Sizes{cell: 22, gap: 0}
cls Sizes:
    Size cell
    Size font
    Size gap

cls<Sizes S, K> Style:
    K child

# children stacked vertically, each showing the whole value
cls<Kinds...> Column:
    Kinds children...

# children side by side, each showing the whole value
cls<Kinds...> Row:
    Kinds children...

# the field Name of the value, shown with the kind of its type
cls<StringLiteral Name> Field:
    Bool unused

# every field of the value, each shown with the kind of its type: Kinds
# are those kinds, in the order of the fields
cls<Kinds...> Fields:
    Kinds children...

map to_pygame:
    for<T> T -> Fields<to_pygame(field_types(T))...>
    for<T, Int N> T[N] -> Grid<N>
    Int, Float, Bool, String -> Label<Text{}>

# ---- dispatch

# A kind of widget: a type K with a generator that writes the Python widget
# showing a value of type V. A program adds kinds by declaring a class and
# an emit generator for it.
trait<V, K> Kind:
    fun emit(K kind, V value) -> String

# the Python widget that shows value, with the kind its type maps to
fun<T> widget(T value) -> String:
    let kind : to_pygame(T)
    return emit_kind(kind, value)

# separate from widget, where the type of kind is still to_pygame(T)
fun<V, K> emit_kind(K kind, V value) -> String:
    if kind is Kind<V>:
        return emit(kind, value)
    return ""s

# the module that builds the widgets of game
gen<G> pygame_tree(G game):
    """
    from rlc.pygame_ui import *


    def build():
        return (
            @widget(game)@
        )
    """

# ---- Python values

# text as a Python string literal
fun py_string(StringLiteral text) -> String:
    let source = s(text)
    let out = "\""s
    let i = 0
    while i < source.size():
        let c = source.get(i)
        if c == '"' or c == '\\':
            out.append('\\')
        if c == '\n':
            out.append("\\n")
        else:
            out.append(c)
        i = i + 1
    out.append('"')
    return out

# the names of Palette, as pygame knows them
fun palette_name(Palette color) -> StringLiteral:
    let names = ["none", "red", "green", "blue", "yellow", "orange", "purple", "black", "white", "gray"]
    return names[as_int(color)]

# a color as Python: a name, an (r, g, b) tuple or None for the theme
fun py_color(Color color) -> String:
    if color is Rgb:
        return "("s + to_string(color.r) + ", "s + to_string(color.g) + ", "s + to_string(color.b) + ")"s
    if color is Palette:
        if as_int(color) == 0:
            return "None"s
        return py_string(palette_name(color))
    return "None"s

# the faces of a cell as a Python list of (text, color) pairs, on one line
fun<Int Count> py_faces(Face[Count] faces) -> String:
    let out = "["s
    let i = 0
    while i < Count:
        if i != 0:
            out.append(", ")
        out.append("(")
        out.append(py_string(faces[i].text))
        out.append(", ")
        out.append(py_color(faces[i].color))
        out.append(")")
        i = i + 1
    out.append("]")
    return out

# the frame of an action keeps where it resumes in a field the interface
# does not show, as to_observation_tensor does
fun is_internal(StringLiteral name) -> Bool:
    return s(name) == "resume_index"

fun<R> has_field(R value, StringLiteral wanted) -> Bool:
    for name, f of value:
        if s(name) == s(wanted):
            return true
    return false

# ---- the widgets of the kinds

fun<Text T, V> emit(Label<T> kind, V value) -> String:
    if s(T.prefix) == "" and s(T.method) == "" and s(T.suffix) == "":
        return "Label()"s
    return "Label(text("s + py_string(T.prefix) + ", "s + py_string(T.method) + ", "s + py_string(T.suffix) + "))"s

# the smallest value of a type a cell shows, which shows its first face
trait<T> Bounded:
    fun lowest(T value) -> Int

fun<Int min, Int max> lowest(BInt<min, max> value) -> Int:
    return min

fun<Int Count, Face[Count] Faces, V> emit(Cell<Count, Faces> kind, V value) -> String:
    let first = 0
    if value is Bounded:
        first = lowest(value)
    if first == 0:
        return "Cell.of("s + py_faces(Faces) + ")"s
    return "Cell.of("s + py_faces(Faces) + ", "s + to_string(first) + ")"s

# the widget of element, with the kind given in kind if there is one,
# otherwise with the kind of its type
fun<K, T> element_widget(K kind, T element) -> String:
    let out = ""s
    let given = false
    for name, child of kind:
        out = emit_kind(child, element)
        given = true
    if given:
        return out
    return widget(element)

fun<T, Int N, Int C, Kinds...> emit(Grid<C, Kinds...> kind, T[N] value) -> String:
    let element = element_widget(kind, value[0])
    return "Grid("s + to_string(C) + ", "s + to_string(N) + ", lambda: "s + element + ")"s

gen<V, Kinds...> emit(Layers<Kinds...> kind, V value):
    """
    Layers(
        @for name, child of kind:
        @emit_kind(child, value)@,
        @end
    )
    """

fun<T, StringLiteral X, StringLiteral Y, Kinds...> scatter(Scatter<X, Y, Kinds...> kind, T element) -> String:
    assert(has_field(element, X) and has_field(element, Y), "Scatter names a field the elements do not have")
    let piece = element_widget(kind, element)
    return "Scatter("s + py_string(X) + ", "s + py_string(Y) + ", lambda: "s + piece + ")"s

fun<T, Int M, StringLiteral X, StringLiteral Y, Kinds...> emit(Scatter<X, Y, Kinds...> kind, BoundedVector<T, M> value) -> String:
    let element : T
    return scatter(kind, element)

fun<T, StringLiteral X, StringLiteral Y, Kinds...> emit(Scatter<X, Y, Kinds...> kind, Vector<T> value) -> String:
    let element : T
    return scatter(kind, element)

fun<T, Int N, StringLiteral X, StringLiteral Y, Kinds...> emit(Scatter<X, Y, Kinds...> kind, T[N] value) -> String:
    return scatter(kind, value[0])

fun<StringLiteral Title, K, V> emit(Titled<Title, K> kind, V value) -> String:
    return "Row(Label(lambda v: "s + py_string(Title) + "), "s + emit_kind(kind.child, value) + ")"s

# a size as Python: a number, or None for the size of the theme
fun py_size(Size size) -> String:
    if size is Int:
        return to_string(size)
    return "None"s

fun<Sizes S, K, V> emit(Style<S, K> kind, V value) -> String:
    let sizes = "cell="s + py_size(S.cell) + ", font="s + py_size(S.font) + ", gap="s + py_size(S.gap)
    return "Style("s + emit_kind(kind.child, value) + ", "s + sizes + ")"s

gen<V, Kinds...> emit(Column<Kinds...> kind, V value):
    """
    Column(
        @for name, child of kind:
        @emit_kind(child, value)@,
        @end
    )
    """

gen<V, Kinds...> emit(Row<Kinds...> kind, V value):
    """
    Row(
        @for name, child of kind:
        @emit_kind(child, value)@,
        @end
    )
    """

fun<StringLiteral Name, V> emit(Field<Name> kind, V value) -> String:
    assert(has_field(value, Name), "Field names a field the shown type does not have")
    return field_widget(value, Name)

gen<V> field_widget(V value, StringLiteral wanted):
    """
    Fields({
        @for name, f of value:
        @if s(name) == s(wanted):
        "@name@": @widget(f)@,
        @end
        @end
    })
    """

gen<V, Kinds...> emit(Fields<Kinds...> kind, V value):
    """
    Fields({
        @for name, f of value:
        @if !is_internal(name):
        "@name@": @widget(f)@,
        @end
        @end
    })
    """
