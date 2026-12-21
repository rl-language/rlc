# Draws the scene of a game (see ui/scene.rl) with pygame.
#
# The scene becomes a tree of Python widgets (python/rlc/pygame_ui): each
# kind has an emit function that writes the Python of its widget, which the
# interpreter runs when rlc-pygame game_ui.rl opens the window.

import string
import ui.bindings
import range
import bounded_arg
import collections.vector
import ui.scene
import action

# ---- dispatch

# A kind of widget: a type K with a generator that writes the Python widget
# showing a value of type V. A program adds kinds by declaring a class and
# an emit generator for it.
trait<V, K> Kind:
    fun emit(K kind, V value) -> String

fun<K, G, T> py_bindings(K kind, UIScope<G> scope, Int limit, T element) -> String:
    let params = "lambda"s
    let i = scope.names.size()
    bind_indices(kind, scope, limit, element)
    while i < scope.names.size():
        params.append(" i")
        params.append(to_string(i))
        i = i + 1
        if i < scope.names.size():
            params.append(",")
    params.append(": ")
    return params

fun<G> end_bindings(UIScope<G> scope, Int start) -> String:
    let count = scope.names.size() - start
    unbind_indices(scope, start)
    if count == 0:
        return ""s
    return ", bindings="s + to_string(count)

fun py_argument(BindingExpression expr) -> String:
    let out = ""s
    let dynamic = false
    let i = 0
    while i < expr.terms.size():
        let term = expr.terms.get(i)
        if i != 0:
            out.append(", ")
        if term.position < 0:
            out.append(to_string(term.constant))
        else:
            if term.path_index:
                out.append("ReadIndex("s + to_string(term.position) + ")"s)
                dynamic = true
            else if length(term.field) != 0:
                out.append("ReadField("s + to_string(term.position) + ", "s + py_string(term.field) + ")"s)
                dynamic = true
            else:
                out.append("i")
                out.append(to_string(term.position))
        i = i + 1
    if dynamic or expr.terms.size() > 1:
        return "Binding(("s + out + ",))"s
    return out

fun py_click(ResolvedClick click) -> String:
    let out = "Click("s + to_string(click.button) + ", "s + py_string(click.name) + ", ("s
    let i = 0
    while i < click.arguments.size():
        out.append(py_argument(click.arguments.get(i)))
        out.append(", ")
        i = i + 1
    out.append(")")
    if !click.callback:
        out.append(", (")
        i = 0
        while i < click.bounds.size():
            let bound = click.bounds.get(i)
            if bound.bounded:
                out.append("("s + to_string(bound.low) + ", "s + to_string(bound.high) + ")"s)
            else:
                out.append("None")
            out.append(", ")
            i = i + 1
        out.append(")")
    out.append(")")
    return out

fun event_code(Vector<ResolvedClick> clicks) -> String:
    let out = ""s
    let i = 0
    while i < clicks.size():
        if i != 0:
            out.append(", ")
        out.append(py_click(clicks.get(i)))
        i = i + 1
    return out

fun interactive_widget(String child, String handlers) -> String:
    if handlers.size() == 0:
        return child
    return "Interactive("s + child + ", "s + handlers + ")"s

trait<G, V, K> ScopedKind:
    fun emit(K kind, V value, UIScope<G> scope) -> String

trait<G, V, P, K> TraversalKind:
    fun emit(K kind, V value, UIScope<G> scope, P pending) -> String

fun<T> widget(T value) -> String:
    let scope : UIScope<T>
    return widget(value, scope)

fun<T, G> widget(T value, UIScope<G> scope) -> String:
    let empty : Cursor<Path<T>, Events<>>
    return widget(value, scope, empty)

fun<T, G, C, P> widget(T value, UIScope<G> scope, Cursor<C, P> pending) -> String:
    let kind : to_scene(C)
    let previous = scope.scene_location
    scope.scene_location = source_location(to_scene(C))
    let result = simulation_widget(kind, value, scope, pending)
    scope.scene_location = previous
    scope.event_location = previous
    return result

# Enter a new simulation value even when an explicit child overrides to_scene.
fun<K, V, G, C, P> simulation_widget(K kind, V value, UIScope<G> scope, Cursor<C, P> pending) -> String:
    enter_simulation(scope, pending.path, value)
    let active : Cursor<C, pending_events(C, P)>
    let result = emit_kind(kind, value, scope, active)
    leave_simulation(scope, pending.path)
    return result

fun<V, K, G> emit_kind(K kind, V value, UIScope<G> scope) -> String:
    let empty : Cursor<Path<V>, Events<>>
    return emit_kind(kind, value, scope, empty)

fun<V, K, G, C, P> emit_kind(K kind, V value, UIScope<G> scope, Cursor<C, P> pending) -> String:
    let code = event_code(kind_events(scope, kind, pending.handlers))
    let rest : Cursor<C, child_events(K, P)>
    return interactive_widget(emit_child(kind, value, scope, rest), code)

fun<Ctx, V, K, G, P> emit_child(K kind, V value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    if kind is TraversalKind<G, V, Cursor<Ctx, P>>:
        return emit(kind, value, scope, pending)
    else:
        if kind is ScopedKind<G, V>:
            return emit(kind, value, scope)
        else:
            if kind is Kind<V>:
                return emit(kind, value)
    return ""s

fun<V, StringLiteral Title, Handlers...> emit(Button<Title, Handlers...> kind, V value) -> String:
    return "Button("s + py_string(Title) + ")"s

fun<Ctx, V, G, K, P, Handlers...> emit(WithEvents<K, Handlers...> kind, V value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    return emit_kind(kind.child, value, scope, pending)

# the module that builds the widgets of game
fun<G> pygame_tree(G game) -> String:
    let scope : UIScope<G>
    let tree = widget(game, scope)
    let out = pygame_module(tree)
    if scope.interactive:
        out.append("\n\nbuild.callbacks = [")
        let i = 0
        while i < scope.callbacks.size():
            let callback = scope.callbacks.get(i)
            out.append("("s + py_string(callback.name) + ", "s + to_string(callback.arity) + "), "s)
            i = i + 1
        out.append("]\n")
    return out

gen pygame_module(String tree):
    """
    from rlc.pygame_ui import *


    def build():
        return (
            @tree@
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
fun<Ctx, G, P, K, T> element_widget(K kind, T element, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    let out = ""s
    let given = false
    for name, child of kind:
        if !(child is UIIndex):
            assert(!given, "only one element widget can be given")
            out = simulation_widget(child, element, scope, pending)
            given = true
    if given:
        return out
    return widget(element, scope, pending)

fun<Ctx, G, P, T, Int N, Int C, Kinds...> emit(Grid<C, Kinds...> kind, T[N] value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    let start = scope.names.size()
    let params = py_bindings(kind, scope, 2, value[0])
    let indexed : Cursor<indexed_path(Ctx), P>
    let element = element_widget(kind, value[0], scope, indexed)
    return "Grid("s + to_string(C) + ", "s + to_string(N) + ", "s + params + element + end_bindings(scope, start) + ")"s

gen<Ctx, G, P, V, Kinds...> emit(Layers<Kinds...> kind, V value, UIScope<G> scope, Cursor<Ctx, P> pending):
    """
    Layers(
        @for name, child of kind:
        @emit_kind(child, value, scope, pending)@,
        @end
    )
    """

fun<Ctx, G, P, T, StringLiteral X, StringLiteral Y, Kinds...> scatter(Scatter<X, Y, Kinds...> kind, T element, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    assert(has_field(element, X) and has_field(element, Y), "Scatter names a field the elements do not have")
    let start = scope.names.size()
    let params = py_bindings(kind, scope, 1, element)
    let indexed : Cursor<indexed_path(Ctx), P>
    let piece = element_widget(kind, element, scope, indexed)
    return "Scatter("s + py_string(X) + ", "s + py_string(Y) + ", "s + params + piece + end_bindings(scope, start) + ")"s

fun<Ctx, G, P, T, Int M, StringLiteral X, StringLiteral Y, Kinds...> emit(Scatter<X, Y, Kinds...> kind, BoundedVector<T, M> value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    let element : T
    return scatter(kind, element, scope, pending)

fun<Ctx, G, P, T, StringLiteral X, StringLiteral Y, Kinds...> emit(Scatter<X, Y, Kinds...> kind, Vector<T> value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    let element : T
    return scatter(kind, element, scope, pending)

fun<Ctx, G, P, T, Int N, StringLiteral X, StringLiteral Y, Kinds...> emit(Scatter<X, Y, Kinds...> kind, T[N] value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    return scatter(kind, value[0], scope, pending)

fun<Ctx, G, P, StringLiteral Title, K, V> emit(Titled<Title, K> kind, V value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    return "Titled("s + py_string(Title) + ", "s + emit_kind(kind.child, value, scope, pending) + ")"s

# a size as Python: a number, or None for the size of the theme
fun py_size(Size size) -> String:
    if size is Int:
        return to_string(size)
    return "None"s

fun<Ctx, G, P, Sizes S, K, V> emit(Style<S, K> kind, V value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    let sizes = "cell="s + py_size(S.cell) + ", font="s + py_size(S.font) + ", gap="s + py_size(S.gap)
    return "Style("s + emit_kind(kind.child, value, scope, pending) + ", "s + sizes + ")"s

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

fun<Ctx, G, P, T, Kinds...> list_widget(List<Kinds...> kind, T element, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    let start = scope.names.size()
    let params = py_bindings(kind, scope, 1, element)
    let indexed : Cursor<indexed_path(Ctx), P>
    let item = element_widget(kind, element, scope, indexed)
    return "List("s + params + item + end_bindings(scope, start) + ")"s

fun<Ctx, G, P, T, Int M, Kinds...> emit(List<Kinds...> kind, BoundedVector<T, M> value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    let element : T
    return list_widget(kind, element, scope, pending)

fun<Ctx, G, P, T, Kinds...> emit(List<Kinds...> kind, Vector<T> value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    let element : T
    return list_widget(kind, element, scope, pending)

fun<Ctx, G, P, T, Int N, Kinds...> emit(List<Kinds...> kind, T[N] value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    return list_widget(kind, value[0], scope, pending)

gen<Ctx, G, P, V, Kinds...> emit(Column<Kinds...> kind, V value, UIScope<G> scope, Cursor<Ctx, P> pending):
    """
    Column(
        @for name, child of kind:
        @emit_kind(child, value, scope, pending)@,
        @end
    )
    """

gen<Ctx, G, P, V, Kinds...> emit(Row<Kinds...> kind, V value, UIScope<G> scope, Cursor<Ctx, P> pending):
    """
    Row(
        @for name, child of kind:
        @emit_kind(child, value, scope, pending)@,
        @end
    )
    """

fun<Ctx, G, P, StringLiteral Name, V, Kinds...> emit(Field<Name, Kinds...> kind, V value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    assert(has_field(value, Name), "Field names a field the shown type does not have")
    return field_widget(kind, value, Name, scope, pending)

# the widget of the field named wanted, with the kind given in kind if there
# is one
fun<Ctx, G, P, K, V> field_widget(K kind, V value, StringLiteral wanted, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    let out = ""s
    let paths : paths_type(Ctx)
    for name, f, path of value, paths:
        if s(name) == s(wanted):
            out = "Field("s + py_string(name) + ", "s + element_widget(kind, f, scope, at_field(pending, path)) + ")"s
    return out

fun<Ctx, G, P, V, Kinds...> emit(Fields<Kinds...> kind, V value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    let paths : paths_type(Ctx)
    return emit_fields(value, paths, scope, pending)

gen<Ctx, G, P, V, F> emit_fields(V value, F paths, UIScope<G> scope, Cursor<Ctx, P> pending):
    """
    Fields({
        @for name, f, path of value, paths:
        @if !is_internal(name):
        "@name@": @widget(f, scope, at_field(pending, path))@,
        @end
        @end
    })
    """

fun<Ctx, G, P, T, Int Columns, Int Rows> emit(Grid2D kind, T[Columns][Rows] value, UIScope<G> scope, Cursor<Ctx, P> pending) -> String:
    return emit(matrix_layout(value), value, scope, pending)
