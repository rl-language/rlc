# Draws the scene of a game (see ui/scene.rl) with pygame.
#
# The scene becomes a tree of Python widgets (python/rlc/pygame_ui): each
# kind has an emit function that writes the Python of its widget, which the
# interpreter runs when rlc-pygame game_ui.rl opens the window.

import string
import range
import bounded_arg
import collections.vector
import ui.scene

# ---- dispatch

# A kind of widget: a type K with a generator that writes the Python widget
# showing a value of type V. A program adds kinds by declaring a class and
# an emit generator for it.
trait<V, K> Kind:
    fun emit(K kind, V value) -> String

# the Python widget that shows value, with the kind its type maps to
fun<T> widget(T value) -> String:
    let kind : to_scene(T)
    return emit_kind(kind, value)

# separate from widget, where the type of kind is still to_scene(T)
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
    return "Titled("s + py_string(Title) + ", "s + emit_kind(kind.child, value) + ")"s

# a size as Python: a number, or None for the size of the theme
fun py_size(Size size) -> String:
    if size is Int:
        return to_string(size)
    return "None"s

fun<Sizes S, K, V> emit(Style<S, K> kind, V value) -> String:
    let sizes = "cell="s + py_size(S.cell) + ", font="s + py_size(S.font) + ", gap="s + py_size(S.gap)
    return "Style("s + emit_kind(kind.child, value) + ", "s + sizes + ")"s

# the functions the compiler declares for each enum
trait<T> EnumMembers:
    fun max(T value) -> Int
    fun from_int(T value, Int index)
    fun as_string_literal(T value) -> StringLiteral

fun<V> emit(EnumLabel kind, V value) -> String:
    let out = "Label(names(["s
    let member : V
    if member is EnumMembers:
        let i = 0
        while i <= max(member):
            from_int(member, i)
            if i != 0:
                out.append(", ")
            out.append(py_string(as_string_literal(member)))
            i = i + 1
    out.append("]))")
    return out

fun<T, Kinds...> list_widget(List<Kinds...> kind, T element) -> String:
    return "List(lambda: "s + element_widget(kind, element) + ")"s

fun<T, Int M, Kinds...> emit(List<Kinds...> kind, BoundedVector<T, M> value) -> String:
    let element : T
    return list_widget(kind, element)

fun<T, Kinds...> emit(List<Kinds...> kind, Vector<T> value) -> String:
    let element : T
    return list_widget(kind, element)

fun<T, Int N, Kinds...> emit(List<Kinds...> kind, T[N] value) -> String:
    return list_widget(kind, value[0])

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

fun<StringLiteral Name, V, Kinds...> emit(Field<Name, Kinds...> kind, V value) -> String:
    assert(has_field(value, Name), "Field names a field the shown type does not have")
    return field_widget(kind, value, Name)

# the widget of the field named wanted, with the kind given in kind if there
# is one
fun<K, V> field_widget(K kind, V value, StringLiteral wanted) -> String:
    let out = ""s
    for name, f of value:
        if s(name) == s(wanted):
            out = "Field("s + py_string(name) + ", "s + element_widget(kind, f) + ")"s
    return out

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
