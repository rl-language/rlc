# Draws the scene of a game (see ui/scene.rl) with pygame.
#
# The scene becomes a tree of Python widgets (python/rlc/pygame_ui): each
# kind has an emit function that writes the Python of its widget, which the
# interpreter runs when rlc-pygame game_ui.rl opens the window.

import string
import diagnostics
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

# The scope belongs to the branch being generated. Python lambda parameters
# use positions so user-provided index names never become Python source.
cls<G> UIScope:
    Vector<String> names
    Bool interactive
    String callbacks
    StringLiteral scene_location
    StringLiteral event_location

trait<T> UIIndex:
    fun index_name(T index) -> StringLiteral

fun<StringLiteral Name> index_name(Index<Name> index) -> StringLiteral:
    return Name

fun<G> lookup_index(UIScope<G> scope, StringLiteral name) -> Int:
    let i = 0
    while i < scope.names.size():
        if scope.names.get(i) == s(name):
            return i
        i = i + 1
    return -1

fun<K, G> bind_indices(K kind, UIScope<G> scope, Int limit) -> String:
    let params = "lambda"s
    let start = scope.names.size()
    for field, child of kind:
        if child is UIIndex:
            let name = index_name(child)
            if lookup_index(scope, name) >= 0:
                error_at(scope.scene_location, "duplicate UI index binding "s + py_string(name))
            if scope.names.size() - start >= limit:
                error_at(scope.scene_location, "too many index bindings for collection")
            if start == scope.names.size():
                params.append(" ")
            else:
                params.append(", ")
            params.append("i")
            params.append(to_string(scope.names.size()))
            scope.names.append(s(name))
    params.append(": ")
    return params

fun<G> end_bindings(UIScope<G> scope, Int start) -> String:
    let count = scope.names.size() - start
    scope.names.resize(start)
    if count == 0:
        return ""s
    return ", bindings="s + to_string(count)

trait<T> UIBounded:
    fun ui_bounds(T value) -> String

fun<Int Lo, Int Hi> ui_bounds(BInt<Lo, Hi> value) -> String:
    return "("s + to_string(Lo) + ", "s + to_string(Hi) + ")"s

trait<G, T> UICallback:
    fun check_callback(UIScope<G> scope, T callback, Int count)
    fun callback_name(T callback) -> StringLiteral

fun<Function F> callback_name(Callback<F> callback) -> StringLiteral:
    return function_name(F)

fun callback_arity(type F, type G) -> Int:
    if !(function_result(F) is Void):
        return -1
    let count = -1
    for A in function_inputs(F):
        if count == -1:
            if !(A is G):
                return -1
        else:
            if !(A is Int):
                return -1
        count = count + 1
    return count

fun<G, Function F> check_callback(UIScope<G> scope, Callback<F> callback, Int count):
    if callback_arity(F, G) != count:
        let message = s(function_name(F)) + " must return Void and take "s + s(type_name(G))
        let i = 0
        while i < count:
            message.append(", Int")
            i = i + 1
        error_at(scope.event_location, message)

fun<G, A, E> click_spec(UIScope<G> scope, A action, E event, Int button) -> String:
    scope.interactive = true
    let args = "("s
    let count = 0
    for field, arg of event:
        if arg is UIIndex:
            let position = lookup_index(scope, index_name(arg))
            if position < 0:
                let message = "unbound UI index "s + py_string(index_name(arg)) + " in "s + s(type_name(A))
                message.append(". Available indices: ")
                if scope.names.size() == 0:
                    message.append("none")
                let i = 0
                while i < scope.names.size():
                    if i != 0:
                        message.append(", ")
                    message.append(scope.names.get(i))
                    i = i + 1
                error_at(scope.event_location, message)
            args.append("i")
            args.append(to_string(position))
            args.append(", ")
            count = count + 1
        else:
            error_at(scope.event_location, "event arguments must be Index bindings")
    args.append(")")
    let out = "Click("s + to_string(button) + ", "s
    if action is UICallback<G>:
        check_callback(scope, action, count)
        let name = py_string(callback_name(action))
        scope.callbacks.append("("s + name + ", "s + to_string(count) + "), "s)
        return out + name + ", "s + args + ")"s
    else:
        if action is ApplicableTo<G>:
            let bounds = "("s
            let expected = 0
            for name, argument of action:
                if argument is Int:
                    bounds.append("None")
                else:
                    if argument is UIBounded:
                        bounds.append(ui_bounds(argument))
                    else:
                        error_at(scope.event_location, "UI index requires an Int or BInt action argument")
                bounds.append(", ")
                expected = expected + 1
            if count != expected:
                let message = s(type_name(A)) + " expects "s + to_string(expected)
                message.append(" UI binding")
                if expected != 1:
                    message.append("s")
                message.append(", received ")
                message.append(to_string(count))
                error_at(scope.event_location, message)
            return out + py_string(type_name(A)) + ", "s + args + ", "s + bounds + "))"s
        else:
            error_at(scope.event_location, "UI action cannot be applied to this game")
    return ""s

trait<G, E> UIEvent:
    fun emit_event(UIScope<G> scope, E handler) -> String

fun<G, E> event_code(UIScope<G> scope, E handler) -> String:
    if handler is UIEvent<G>:
        return emit_event(scope, handler)
    error_at(scope.event_location, "unknown UI event")
    return ""s

fun<G, A, Args...> emit_event(UIScope<G> scope, OnClick<A, Args...> handler) -> String:
    let action : A
    return click_spec(scope, action, handler, 1)

fun<G, A, Args...> emit_event(UIScope<G> scope, OnRightClick<A, Args...> handler) -> String:
    let action : A
    return click_spec(scope, action, handler, 3)

fun<G, Handlers...> emit_event(UIScope<G> scope, Events<Handlers...> group) -> String:
    let out = ""s
    for name, handler of group:
        if out.size() != 0:
            out.append(", ")
        out.append(event_code(scope, handler))
    return out

fun interactive_widget(String child, String handlers) -> String:
    if handlers.size() == 0:
        return child
    return "Interactive("s + child + ", "s + handlers + ")"s

trait<G, V, K> ScopedKind:
    fun emit(K kind, V value, UIScope<G> scope) -> String

fun<T> widget(T value) -> String:
    let scope : UIScope<T>
    return widget(value, scope)

fun<T, G> widget(T value, UIScope<G> scope) -> String:
    let kind : to_scene(T)
    let previous = scope.scene_location
    scope.scene_location = source_location(to_scene(T))
    let result = emit_kind(kind, value, scope)
    scope.scene_location = previous
    scope.event_location = previous
    return result

fun<V, K, G> emit_kind(K kind, V value, UIScope<G> scope) -> String:
    let handlers : events(K)
    scope.event_location = source_location(events(K))
    let code = event_code(scope, handlers)
    scope.event_location = scope.scene_location
    if kind is ScopedKind<G, V>:
        return interactive_widget(emit(kind, value, scope), code)
    else:
        if kind is Kind<V>:
            return interactive_widget(emit(kind, value), code)
    return ""s

fun<V, G, StringLiteral Title, Handlers...> emit(Button<Title, Handlers...> kind, V value, UIScope<G> scope) -> String:
    let handlers : Events<Handlers...>
    return interactive_widget("Button("s + py_string(Title) + ")"s, event_code(scope, handlers))

fun<V, G, K, Handlers...> emit(WithEvents<K, Handlers...> kind, V value, UIScope<G> scope) -> String:
    let handlers : Events<Handlers...>
    return interactive_widget(emit_kind(kind.child, value, scope), event_code(scope, handlers))

# the module that builds the widgets of game
fun<G> pygame_tree(G game) -> String:
    let scope : UIScope<G>
    let tree = widget(game, scope)
    let out = pygame_module(tree)
    if scope.interactive:
        out.append("\n\nbuild.callbacks = [")
        out.append(scope.callbacks)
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
fun<G, K, T> element_widget(K kind, T element, UIScope<G> scope) -> String:
    let out = ""s
    let given = false
    for name, child of kind:
        if !(child is UIIndex):
            assert(!given, "only one element widget can be given")
            out = emit_kind(child, element, scope)
            given = true
    if given:
        return out
    return widget(element, scope)

fun<G, T, Int N, Int C, Kinds...> emit(Grid<C, Kinds...> kind, T[N] value, UIScope<G> scope) -> String:
    let start = scope.names.size()
    let params = bind_indices(kind, scope, 2)
    let element = element_widget(kind, value[0], scope)
    return "Grid("s + to_string(C) + ", "s + to_string(N) + ", "s + params + element + end_bindings(scope, start) + ")"s

gen<G, V, Kinds...> emit(Layers<Kinds...> kind, V value, UIScope<G> scope):
    """
    Layers(
        @for name, child of kind:
        @emit_kind(child, value, scope)@,
        @end
    )
    """

fun<G, T, StringLiteral X, StringLiteral Y, Kinds...> scatter(Scatter<X, Y, Kinds...> kind, T element, UIScope<G> scope) -> String:
    assert(has_field(element, X) and has_field(element, Y), "Scatter names a field the elements do not have")
    let start = scope.names.size()
    let params = bind_indices(kind, scope, 1)
    let piece = element_widget(kind, element, scope)
    return "Scatter("s + py_string(X) + ", "s + py_string(Y) + ", "s + params + piece + end_bindings(scope, start) + ")"s

fun<G, T, Int M, StringLiteral X, StringLiteral Y, Kinds...> emit(Scatter<X, Y, Kinds...> kind, BoundedVector<T, M> value, UIScope<G> scope) -> String:
    let element : T
    return scatter(kind, element, scope)

fun<G, T, StringLiteral X, StringLiteral Y, Kinds...> emit(Scatter<X, Y, Kinds...> kind, Vector<T> value, UIScope<G> scope) -> String:
    let element : T
    return scatter(kind, element, scope)

fun<G, T, Int N, StringLiteral X, StringLiteral Y, Kinds...> emit(Scatter<X, Y, Kinds...> kind, T[N] value, UIScope<G> scope) -> String:
    return scatter(kind, value[0], scope)

fun<G, StringLiteral Title, K, V> emit(Titled<Title, K> kind, V value, UIScope<G> scope) -> String:
    return "Titled("s + py_string(Title) + ", "s + emit_kind(kind.child, value, scope) + ")"s

# a size as Python: a number, or None for the size of the theme
fun py_size(Size size) -> String:
    if size is Int:
        return to_string(size)
    return "None"s

fun<G, Sizes S, K, V> emit(Style<S, K> kind, V value, UIScope<G> scope) -> String:
    let sizes = "cell="s + py_size(S.cell) + ", font="s + py_size(S.font) + ", gap="s + py_size(S.gap)
    return "Style("s + emit_kind(kind.child, value, scope) + ", "s + sizes + ")"s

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

fun<G, T, Kinds...> list_widget(List<Kinds...> kind, T element, UIScope<G> scope) -> String:
    let start = scope.names.size()
    let params = bind_indices(kind, scope, 1)
    let item = element_widget(kind, element, scope)
    return "List("s + params + item + end_bindings(scope, start) + ")"s

fun<G, T, Int M, Kinds...> emit(List<Kinds...> kind, BoundedVector<T, M> value, UIScope<G> scope) -> String:
    let element : T
    return list_widget(kind, element, scope)

fun<G, T, Kinds...> emit(List<Kinds...> kind, Vector<T> value, UIScope<G> scope) -> String:
    let element : T
    return list_widget(kind, element, scope)

fun<G, T, Int N, Kinds...> emit(List<Kinds...> kind, T[N] value, UIScope<G> scope) -> String:
    return list_widget(kind, value[0], scope)

gen<G, V, Kinds...> emit(Column<Kinds...> kind, V value, UIScope<G> scope):
    """
    Column(
        @for name, child of kind:
        @emit_kind(child, value, scope)@,
        @end
    )
    """

gen<G, V, Kinds...> emit(Row<Kinds...> kind, V value, UIScope<G> scope):
    """
    Row(
        @for name, child of kind:
        @emit_kind(child, value, scope)@,
        @end
    )
    """

fun<G, StringLiteral Name, V, Kinds...> emit(Field<Name, Kinds...> kind, V value, UIScope<G> scope) -> String:
    assert(has_field(value, Name), "Field names a field the shown type does not have")
    return field_widget(kind, value, Name, scope)

# the widget of the field named wanted, with the kind given in kind if there
# is one
fun<G, K, V> field_widget(K kind, V value, StringLiteral wanted, UIScope<G> scope) -> String:
    let out = ""s
    for name, f of value:
        if s(name) == s(wanted):
            out = "Field("s + py_string(name) + ", "s + element_widget(kind, f, scope) + ")"s
    return out

gen<G, V, Kinds...> emit(Fields<Kinds...> kind, V value, UIScope<G> scope):
    """
    Fields({
        @for name, f of value:
        @if !is_internal(name):
        "@name@": @widget(f, scope)@,
        @end
        @end
    })
    """
