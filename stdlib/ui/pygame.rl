# Generates a pygame user interface for a game.
#
# The interface is a tree of Python widgets (python/rlc/pygame_ui) that shows
# the state of the game: each frame, the root receives the game and every
# container hands each child its part of it. This file writes the Python
# that builds that tree, with generators run by the interpreter:
#
#     rlc-pygame game_ui.rl
#
# By default a class is shown as its fields, named after them, an array as a
# grid and a number, a boolean or a string as a label. A program changes how
# a type is shown by declaring a generator named py for it, which writes the
# Python widget, usually by calling the generators of this file:
#
#     gen py(Board board):
#         """
#         @column([label("f'player {v.current}'"), field("slots", grid(board.slots, 3))])@
#         """

import string
import range

# ---- default widget kinds

cls<S> Label:
    Bool unused

# one named child for each field of S
cls<S> Fields:
    Bool unused

# S is an array of Columns columns
cls<S, Int Columns> Grid:
    Bool unused

map to_pygame:
    for<T> T -> Fields<T>
    for<T, Int N> T[N] -> Grid<T[N], N>
    Int -> Label<Int>
    Float -> Label<Float>
    Bool -> Label<Bool>
    String -> Label<String>

# ---- dispatch

# the generator a program declares for one of its types
trait<T> Custom:
    fun py(T value) -> String

# the default generator of a widget kind
trait<V, K> Kind:
    fun emit(K kind, V value) -> String

# The Python widget that shows value: the py generator of its type, if the
# program declares one, else the default of its kind. The traits let these
# templates find the generators the program declares, which a direct call
# would not, since calls in templates are resolved when they are checked.
fun<T> widget(T value) -> String:
    if value is Custom:
        return py(value)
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

# ---- colors

cls Color:
    Int r
    Int g
    Int b
    Bool set

fun rgb(Int r, Int g, Int b) -> Color:
    let color : Color
    color.r = r
    color.g = g
    color.b = b
    color.set = true
    return color

# the color of the theme
fun no_color() -> Color:
    let color : Color
    return color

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

gen py_color(Color color):
    """
    @if color.set:
    (@color.r@, @color.g@, @color.b@)
    @else:
    None
    @end
    """

# a Python list of texts, on one line
fun<Int Count> py_strings(StringLiteral[Count] texts) -> String:
    let out = "["s
    let i = 0
    while i < Count:
        if i != 0:
            out.append(", ")
        out.append(py_string(texts[i]))
        i = i + 1
    out.append("]")
    return out

# a Python list of colors, on one line
fun<Int Count> py_colors(Color[Count] colors) -> String:
    let out = "["s
    let i = 0
    while i < Count:
        if i != 0:
            out.append(", ")
        out.append(py_color(colors[i]))
        i = i + 1
    out.append("]")
    return out

# the frame of an action keeps where it resumes in a field the interface
# does not show, as to_observation_tensor does
fun is_internal(StringLiteral name) -> Bool:
    return s(name) == "resume_index"

fun<Int K> contains(StringLiteral[K] names, StringLiteral name) -> Bool:
    let wanted = s(name)
    let i = 0
    while i < K:
        if wanted.equal(names[i]):
            return true
        i = i + 1
    return false

# ---- generators programs call

# a label showing text, a Python expression of the shown value v
gen label(StringLiteral text):
    """
    Label(lambda v: @text@)
    """

# A square showing the text and the color at the index value.value: a
# bounded integer or an enum. no_color() keeps the color of the theme.
gen<Int Count> cell(StringLiteral[Count] texts, Color[Count] colors):
    """
    Cell(
        text=lambda v: @py_strings(texts)@[v.value],
        color=lambda v: @py_colors(colors)@[v.value],
    )
    """

# children stacked vertically, each showing the same value
gen<Int Count> column(String[Count] children):
    """
    Column(
        @for i in range(Count):
        @children[i]@,
        @end
    )
    """

# children side by side, each showing the same value
gen<Int Count> row(String[Count] children):
    """
    Row(
        @for i in range(Count):
        @children[i]@,
        @end
    )
    """

# shows the field name of the value with child
gen field(StringLiteral name, String child):
    """
    Fields({"@name@": @child@})
    """

# the fields of value, each shown as usual
gen<R> fields(R value):
    """
    Fields({
        @for name, f of value:
        @if !is_internal(name):
        "@name@": @widget(f)@,
        @end
        @end
    })
    """

# the listed fields of value only, each shown as usual
gen<R, Int Count> only(R value, StringLiteral[Count] names):
    """
    Fields({
        @for name, f of value:
        @if contains(names, name):
        "@name@": @widget(f)@,
        @end
        @end
    })
    """

# the elements of value in a grid of the given number of columns
gen<E, Int M> grid(E[M] value, Int columns):
    """
    Grid(@columns@, @M@, lambda: @widget(value[0])@)
    """

# ---- defaults of the kinds

gen<S> emit(Label<S> kind, S value):
    """
    Label()
    """

gen<S> emit(Fields<S> kind, S value):
    """
    @fields(value)@
    """

gen<T, Int N, Int C> emit(Grid<T[N], C> kind, T[N] value):
    """
    @grid(value, C)@
    """
