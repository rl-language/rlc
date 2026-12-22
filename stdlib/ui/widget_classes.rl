# Writes the interface of a game as classes, one for each distinct widget,
# in the language L of a backend: ui/python_classes.rl for pygame and
# ui/javascript_classes.rl for a browser canvas.
#
# Each kind of the scene (see ui/scene.rl) decides here what its widget
# shows: its children and the fields each child receives, the faces of a
# cell, the text of a label, and what a click does. The backend writes that
# as a class of its language, with one template for each kind.
#
# A class is declared once for each distinct body. Two places of the scene
# that produce the same body share it, so the cells of a board are one
# class, while a cell that is clickable differs from one that is not.
#
# A widget is built with indices, the positions of the elements of the
# enclosing collections, outermost first. The PathIndex<Int, N> that a
# simulation_events rule captures is the index N.

import string
import range
import ui.bindings
import ui.scene
import ui.values
import collections.vector
import bounded_arg
import action

# A child as its parent holds it: the attribute that holds it, its class,
# and the fields that lead from the value of the parent to its own, as
# "turn_count.value", or "" for the same value.
cls Child:
    String attribute
    String name
    String access

# A widget: its class, declared, or still to declare with base and body.
cls Emitted:
    Child child
    Bool pending
    String base
    String body
    # a text that names the class better than its path, as "End move"
    String caption

fun widget_class(String base, String body, String attribute) -> Emitted:
    let widget : Emitted
    widget.pending = true
    widget.base = base
    widget.body = body
    widget.child.attribute = attribute
    return widget

cls<G, L> Emitter:
    L language
    UIScope<G> scope
    # the declared classes, children first
    String module
    Vector<String> keys
    Vector<String> names
    # the element of each enclosing collection, as the language reads it
    # from the root, and its Int and BInt fields, which Get reads
    Vector<String> elements
    Vector<Vector<String>> element_fields

# ---- names

fun upper(Byte c) -> Byte:
    if c >= 'a' and c <= 'z':
        return c - byte(32)
    return c

fun lower(Byte c) -> Byte:
    if c >= 'A' and c <= 'Z':
        return c + byte(32)
    return c

# EndMove for "End move" or "end_move"
fun camel_case(String text) -> String:
    let out = ""s
    let capital = true
    let i = 0
    while i < text.size():
        let c = text.get(i)
        if is_alphanumeric(c):
            if capital:
                out.append(upper(c))
            else:
                out.append(c)
            capital = false
        else:
            capital = true
        i = i + 1
    return out

# end_move for "End move"
fun snake_case(String text) -> String:
    let out = ""s
    let separate = false
    let i = 0
    while i < text.size():
        let c = text.get(i)
        if is_alphanumeric(c):
            if separate and out.size() != 0:
                out.append('_')
            out.append(lower(c))
            separate = false
        else:
            separate = true
        i = i + 1
    return out

# the name of a type up to its template arguments: Cell for Cell<3, [...]>
fun short_name(StringLiteral name) -> String:
    let text = s(name)
    let out = ""s
    let i = 0
    while i < text.size() and text.get(i) != '<':
        out.append(text.get(i))
        i = i + 1
    return out

cls<Steps...> PathSteps:
    Steps steps...

fun steps_type(type P) -> type:
    return PathSteps<path_steps(P)...>

trait<T> FieldStep:
    fun step_name(T step) -> StringLiteral

fun<StringLiteral Name> step_name(PathField<Name> step) -> StringLiteral:
    return Name

# BoardSlots for Game.board.slots[i0][i1], the root type without fields
fun<P> path_name(P path) -> String:
    let steps : steps_type(P)
    let out = ""s
    for name, step of steps:
        if step is FieldStep:
            out.append(camel_case(s(step_name(step))))
    if out.size() == 0:
        return s(type_name(type path_root(P)))
    return out

# Game.board.slots[i0][i1]
fun<P> path_text(P path) -> String:
    let out = s(type_name(type path_root(P)))
    let steps : steps_type(P)
    let index = 0
    for name, step of steps:
        if step is FieldStep:
            out.append("."s + s(step_name(step)))
        else:
            out.append("[i"s + to_string(index) + "]"s)
            index = index + 1
    return out

# "turn_count.value" for the field turn_count followed by value
fun joined(String first, String second) -> String:
    if first.size() == 0:
        return second
    if second.size() == 0:
        return first
    return first + "."s + second

# ---- the language of a backend

# What a backend writes for each kind, and how it reads the game. In
# click_body, optional tells which arguments can be missing, as a selection
# is while nothing is selected. function_call calls a function of the game
# with the game and arguments, and is missing when it cannot be called or
# one of them is missing. selection_method is the method of a
# widget a Select click selects, which tells whether the selection name
# holds value, and selection_value the value selected under name.
trait<L> Language:
    fun root_value(L language) -> String
    fun index_value(L language, Int position) -> String
    fun array_element(L language, String array, String index) -> String
    fun vector_element(L language, String vector, String index) -> String
    fun read_number(L language, String value) -> String
    fun class_text(L language, String name, String base, String doc, String body) -> String
    fun class_separator(L language) -> String
    fun module_text(L language, String declared, Child root) -> String
    fun label_body(L language, StringLiteral prefix, StringLiteral method, StringLiteral suffix) -> String
    fun cell_body(L language, Vector<Face> faces, Int first) -> String
    fun button_body(L language, String title) -> String
    fun enum_body(L language, Vector<String> names) -> String
    fun container_body(L language, Vector<Child> children) -> String
    fun titled_body(L language, String title, Child child) -> String
    fun styled_body(L language, Sizes sizes, Vector<Child> children) -> String
    fun grid_body(L language, Int columns, Int count, Child item) -> String
    fun list_body(L language, Child item) -> String
    fun scatter_body(L language, String x, String y, Child item) -> String
    fun click_body(L language, ResolvedClick click, Vector<String> arguments, Vector<Bool> optional) -> String
    fun clicks_body(L language, Vector<Int> buttons, Vector<String> clicks) -> String
    fun selection_method(L language, String name, String value) -> String
    fun selection_value(L language, String name) -> String
    fun function_call(L language, String name, Vector<String> arguments) -> String

# ---- declaring classes

fun<G, Language L> named(Emitter<G, L> out, String name) -> Bool:
    let i = 0
    while i < out.names.size():
        if out.names.get(i) == name:
            return true
        i = i + 1
    return false

# The class of widget: an existing class with the same base and body, or a
# new one named suggested.
fun<G, Language L> declare(Emitter<G, L> out, Emitted widget, String suggested, String doc) -> Emitted:
    # A widget that adds nothing to its base, as a label that only shows
    # its value, is the base itself.
    if trimmed(widget.body).size() == 0:
        widget.child.name = widget.base
        widget.pending = false
        return widget
    let key = widget.base + "\n"s + widget.body
    let i = 0
    while i < out.keys.size():
        if out.keys.get(i) == key:
            widget.child.name = out.names.get(i)
            widget.pending = false
            return widget
        i = i + 1
    let name = suggested
    let n = 2
    while named(out, name):
        name = suggested + to_string(n)
        n = n + 1
    out.keys.append(key)
    out.names.append(name)
    out.module.append(trimmed(class_text(out.language, name, widget.base, doc, trimmed(widget.body))))
    out.module.append(class_separator(out.language))
    widget.child.name = name
    widget.pending = false
    return widget

# ---- traversal

trait<G, L, V, P, K> ClassKind:
    fun widget_of(K kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted

# The module of the classes of the interface of game.
fun<T, Language L> widget_classes(T game, L language) -> String:
    let out : Emitter<T, L>
    let root : Cursor<Path<T>, Events<>>
    let scene = class_widget(game, out, root_value(language), root)
    return module_text(language, out.module, scene.child)

# expr is the value as the language reads it from the root, which the
# arguments of clicks that read fields of elements need
fun<T, G, Language L, C, P> class_widget(T value, Emitter<G, L> out, String expr, Cursor<C, P> pending) -> Emitted:
    let kind : to_scene(C)
    let previous = out.scope.scene_location
    out.scope.scene_location = source_location(to_scene(C))
    let result = class_simulation(kind, value, out, expr, pending)
    out.scope.scene_location = previous
    out.scope.event_location = previous
    return result

# Enter a new simulation value even when an explicit child overrides to_scene.
fun<K, V, G, Language L, C, P> class_simulation(K kind, V value, Emitter<G, L> out, String expr, Cursor<C, P> pending) -> Emitted:
    enter_simulation(out.scope, pending.path, value)
    let active : Cursor<C, pending_events(C, P)>
    let result = class_kind(kind, value, out, expr, active)
    leave_simulation(out.scope, pending.path)
    return result

# The widget of kind with the clicks on it, declared under a name made of
# its caption or the path it shows, and its kind.
fun<V, K, G, Language L, C, P> class_kind(K kind, V value, Emitter<G, L> out, String expr, Cursor<C, P> pending) -> Emitted:
    let clicks = kind_events(out.scope, kind, pending.handlers)
    let handlers = ""s
    if clicks.size() != 0:
        handlers = clicks_of(out, clicks)
    let rest : Cursor<C, child_events(K, P)>
    let widget = class_child(kind, value, out, expr, rest)
    if clicks.size() != 0:
        if !widget.pending:
            error_at(out.scope.scene_location, "a click needs a widget of its own, not "s + s(type_name(K)))
        widget.body = trimmed(widget.body)
        if widget.body.size() != 0:
            widget.body.append("\n\n")
        widget.body.append(trimmed(handlers))
    if !widget.pending:
        return widget
    let path : C
    let name = path_name(path)
    if widget.caption.size() != 0:
        name = camel_case(widget.caption)
    return declare(out, widget, name + short_name(type_name(K)), path_text(path) + ": "s + short_name(type_name(K)))

fun<Ctx, V, K, G, Language L, P> class_child(K kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    if kind is ClassKind<G, L, V, Cursor<Ctx, P>>:
        return widget_of(kind, value, out, expr, pending)
    error_at(out.scope.scene_location, "no widget class for "s + s(type_name(K)) + " showing "s + s(type_name(V)))
    let nothing : Emitted
    return nothing

# ---- clicks

# The code of an argument of a click, whose event errors point at.
fun<G, Language L> argument(Emitter<G, L> out, StringLiteral location, BindingExpression expr) -> String:
    return terms_code(out, location, expr, 0, expr.terms.size())

# The sum of the terms of expr from begin to end: constants, indices a path
# captured, fields of the elements it captured, the value of a selection or
# what a function returns.
fun<G, Language L> terms_code(Emitter<G, L> out, StringLiteral location, BindingExpression expr, Int begin, Int end) -> String:
    let code = ""s
    let i = begin
    while i < end:
        let term = expr.terms.get(i)
        let next = i + 1
        if i != begin:
            code.append(" + ")
        if term.position == -2:
            code.append(selection_value(out.language, s(term.selection)))
        else if term.position == -3:
            error_at(location, "Values and Choice are only for the input rules of ActionButtons")
        else if term.position == -4:
            let arguments : Vector<String>
            let j = 0
            while j < term.argument_sizes.size():
                let size = term.argument_sizes.get(j)
                arguments.append(terms_code(out, location, expr, next, next + size))
                next = next + size
                j = j + 1
            code.append(function_call(out.language, s(term.function), arguments))
        else if term.position < 0:
            code.append(to_string(term.constant))
        else if !term.path_index:
            error_at(location, "use a path capture, as in for<I> Game.units[I], instead of a named Index")
        else if length(term.field) != 0:
            if !contains(out.element_fields.get(term.position), s(term.field)):
                error_at(location, "expected an Int or BInt field named "s + s(term.field) + " on the element of the path"s)
            code.append(read_number(out.language, out.elements.get(term.position) + "."s + s(term.field)))
        else:
            code.append(index_value(out.language, term.position))
        if term.position == -2 or term.position == -4:
            if i != begin or next != end:
                error_at(location, "Selected and Call cannot be added to other arguments")
        i = next
    return code

# whether the argument has no value at times, as a selection
fun can_be_missing(BindingExpression expr) -> Bool:
    let position = expr.terms.get(0).position
    return position == -2 or position == -4

# The buttons of a widget and the method that builds what a click does,
# followed by the method that tells whether it is selected when a click
# selects it.
fun<G, Language L> clicks_of(Emitter<G, L> out, Vector<ResolvedClick> clicks) -> String:
    let buttons : Vector<Int>
    let bodies : Vector<String>
    let selection = ""s
    let i = 0
    while i < clicks.size():
        let click = clicks.get(i)
        let arguments : Vector<String>
        let optional : Vector<Bool>
        let j = 0
        while j < click.arguments.size():
            arguments.append(argument(out, click.location, click.arguments.get(j)))
            optional.append(can_be_missing(click.arguments.get(j)))
            j = j + 1
        if click.select and selection.size() == 0:
            selection = selection_method(out.language, s(click.name), arguments.get(0))
        buttons.append(click.button)
        bodies.append(click_body(out.language, click, arguments, optional))
        i = i + 1
    let text = trimmed(clicks_body(out.language, buttons, bodies))
    if selection.size() != 0:
        text.append("\n\n"s + trimmed(selection))
    return text

# ---- for the generators of games
#
# A game can show a kind of its own by declaring it and an overload of
# widget_of for it, which returns the widget of a class built with these
# functions and the templates of the language, as that of ActionButtons
# does.

# A button showing title that makes clicks, declared under a name made of
# the title.
fun<G, Language L> button_class(Emitter<G, L> out, String title, Vector<ResolvedClick> clicks, String doc) -> Emitted:
    let widget = widget_class("Button"s, trimmed(button_body(out.language, title)), snake_case(title))
    if clicks.size() != 0:
        widget.body.append("\n\n"s + clicks_of(out, clicks))
    return declare(out, widget, camel_case(title) + "Button"s, doc)

fun contains(Vector<String> names, String name) -> Bool:
    let i = 0
    while i < names.size():
        if names.get(i) == name:
            return true
        i = i + 1
    return false

fun trimmed(String text) -> String:
    while text.size() != 0 and text.get(text.size() - 1) == '\n':
        text.drop_back(1)
    return text

# ---- leaves

fun<Text T, V, G, Language L, P> widget_of(Label<T> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    return widget_class("Label"s, label_body(out.language, T.prefix, T.method, T.suffix), "label"s)

fun<Int Count, Face[Count] Faces, V, G, Language L, P> widget_of(Cell<Count, Faces> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    let faces : Vector<Face>
    let i = 0
    while i < Count:
        faces.append(Faces[i])
        i = i + 1
    return widget_class("Cell"s, cell_body(out.language, faces, first_face(value)), "cell"s)

fun<V, G, Language L, P, StringLiteral Title, Handlers...> widget_of(Button<Title, Handlers...> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    let widget = widget_class("Button"s, button_body(out.language, s(Title)), snake_case(s(Title)))
    widget.caption = s(Title)
    return widget

fun<G, Language L, A> append_buttons(Emitter<G, L> out, A action, Vector<Emitted> widgets):
    for button in action_buttons(out.scope, action):
        let clicks : Vector<ResolvedClick>
        clicks.append(button.click)
        widgets.append(button_class(out, button.title, clicks, "a button of "s + s(type_name(A))))

fun<V, G, Language L, P, Actions...> widget_of(ActionButtons<Actions...> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    let widgets : Vector<Emitted>
    for name, action of kind:
        append_buttons(out, action, widgets)
    return widget_class("Row"s, container_body(out.language, children_of(widgets)), "actions"s)

fun<V, G, Language L, P, Actions...> widget_of(LegalButtons<Actions...> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    let widgets : Vector<Emitted>
    for name, action of kind:
        append_buttons(out, action, widgets)
    return widget_class("LegalRow"s, container_body(out.language, children_of(widgets)), "actions"s)

fun<V, G, Language L, P> widget_of(EnumLabel kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    let widget = widget_class("EnumLabel"s, enum_body(out.language, enum_names(value)), "label"s)
    widget.caption = short_name(type_name(V))
    return widget

# ---- containers of children that show the value or a field of it

# the children, with attributes made distinct
fun children_of(Vector<Emitted> widgets) -> Vector<Child>:
    let children : Vector<Child>
    let i = 0
    while i < widgets.size():
        let child = widgets.get(i).child
        let j = 0
        while j < i:
            if children.get(j).attribute == child.attribute:
                child.attribute = widgets.get(i).child.attribute + "_"s + to_string(i)
            j = j + 1
        children.append(child)
        i = i + 1
    return children

fun<Ctx, V, G, Language L, P, K> kinds_of(K kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Vector<Child>:
    let widgets : Vector<Emitted>
    for name, child of kind:
        widgets.append(class_kind(child, value, out, expr, pending))
    return children_of(widgets)

fun<Ctx, V, G, Language L, P, Kinds...> widget_of(Column<Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return widget_class("Column"s, container_body(out.language, kinds_of(kind, value, out, expr, pending)), "column"s)

fun<Ctx, V, G, Language L, P, Kinds...> widget_of(Row<Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return widget_class("Row"s, container_body(out.language, kinds_of(kind, value, out, expr, pending)), "row"s)

fun<Ctx, V, G, Language L, P, Kinds...> widget_of(Layers<Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return widget_class("Layers"s, container_body(out.language, kinds_of(kind, value, out, expr, pending)), "layers"s)

fun<G, Language L> titled(Emitter<G, L> out, String title, Child child) -> Emitted:
    let widget = widget_class("Titled"s, titled_body(out.language, title, child), snake_case(title))
    widget.caption = title
    return widget

fun<Ctx, V, G, Language L, P, StringLiteral Title, K> widget_of(Titled<Title, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return titled(out, s(Title), class_kind(kind.child, value, out, expr, pending).child)

fun<Ctx, V, G, Language L, P, Sizes S, K> widget_of(Style<S, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let widgets : Vector<Emitted>
    widgets.append(class_kind(kind.child, value, out, expr, pending))
    return widget_class("Styled"s, styled_body(out.language, S, children_of(widgets)), "styled"s)

fun<Ctx, V, G, Language L, P, K, Handlers...> widget_of(WithEvents<K, Handlers...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return class_child(kind.child, value, out, expr, pending)

# A field is not a widget: its parent passes the field to the widget of
# the field.
fun<Ctx, V, G, Language L, P, StringLiteral Name, Kinds...> widget_of(Field<Name, Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    assert(has_field(value, Name), "Field names a field the shown type does not have")
    let result : Emitted
    let paths : paths_type(Ctx)
    for name, f, path of value, paths:
        if s(name) == s(Name):
            result = class_element(kind, f, out, expr + "."s + s(name), at_field(pending, path))
    result.child.access = joined(s(Name), result.child.access)
    result.child.attribute = s(Name)
    return result

# Each field but the frame's resume index after its name, in a column.
fun<Ctx, V, G, Language L, P, Kinds...> widget_of(Fields<Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let paths : paths_type(Ctx)
    let rows : Vector<Emitted>
    for name, f, path of value, paths:
        if !is_internal(name):
            rows.append(titled_field(f, out, expr + "."s + s(name), s(name), at_field(pending, path)))
    return widget_class("Column"s, container_body(out.language, children_of(rows)), "fields"s)

# The fields Names, as Fields shows them.
fun<Ctx, V, G, Language L, P, Int Count, StringLiteral[Count] Names> widget_of(NamedFields<Count, Names> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let paths : paths_type(Ctx)
    let rows : Vector<Emitted>
    let i = 0
    while i < Count:
        if !has_field(value, Names[i]):
            error_at(out.scope.scene_location, s(type_name(V)) + " has no field named "s + s(Names[i]))
        for name, f, path of value, paths:
            if s(name) == s(Names[i]):
                rows.append(titled_field(f, out, expr + "."s + s(name), s(name), at_field(pending, path)))
        i = i + 1
    return widget_class("Column"s, container_body(out.language, children_of(rows)), "fields"s)

fun<F, G, Language L, C, P> titled_field(F field, Emitter<G, L> out, String expr, String name, Cursor<C, P> pending) -> Emitted:
    let child = class_widget(field, out, expr, pending).child
    child.access = joined(name, child.access)
    let row = titled(out, name + ": "s, child)
    row.caption = ""s
    let path : C
    row = declare(out, row, path_name(path) + "Titled"s, path_text(path) + ": Titled"s)
    row.child.attribute = name
    return row

# ---- collections

# The element of a collection at the next depth, with the kind given in
# kind if there is one, otherwise with the kind of its type.
fun<Ctx, G, Language L, P, K, T> class_element(K kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let result : Emitted
    let given = false
    for name, child of kind:
        if child is UIIndex:
            error_at(out.scope.scene_location, "use a path capture, as in for<I> Game.units[I], instead of a named Index")
        else:
            assert(!given, "only one element widget can be given")
            result = class_simulation(child, element, out, expr, pending)
            given = true
    if !given:
        result = class_widget(element, out, expr, pending)
    return result

fun<Ctx, G, Language L, P, K, T> item_of(K kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Child:
    out.elements.append(expr)
    out.element_fields.append(number_fields(element))
    let indexed : Cursor<indexed_path(Ctx), P>
    let item = class_element(kind, element, out, expr, indexed).child
    out.elements.drop_back(1)
    out.element_fields.drop_back(1)
    item.attribute = "item"s
    return item

fun<Ctx, G, Language L, P, T, Int N, Int C, Kinds...> widget_of(Grid<C, Kinds...> kind, T[N] value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let element = array_element(out.language, expr, index_value(out.language, out.elements.size()))
    let item = item_of(kind, value[0], out, element, pending)
    return widget_class("Grid"s, grid_body(out.language, C, N, item), "grid"s)

fun<Ctx, G, Language L, P, T, Int Columns, Int Rows> widget_of(Grid2D kind, T[Columns][Rows] value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return widget_of(matrix_layout(value), value, out, expr, pending)

fun<Ctx, G, Language L, P, T, K> list_widget(K kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let element_expr = vector_element(out.language, expr, index_value(out.language, out.elements.size()))
    let item = item_of(kind, element, out, element_expr, pending)
    return widget_class("List"s, list_body(out.language, item), "list"s)

fun<Ctx, G, Language L, P, T, Int M, Kinds...> widget_of(List<Kinds...> kind, BoundedVector<T, M> value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let element : T
    return list_widget(kind, element, out, expr, pending)

fun<Ctx, G, Language L, P, T, Kinds...> widget_of(List<Kinds...> kind, Vector<T> value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let element : T
    return list_widget(kind, element, out, expr, pending)

fun<Ctx, G, Language L, P, T, Int N, Kinds...> widget_of(List<Kinds...> kind, T[N] value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return list_widget(kind, value[0], out, expr, pending)

fun<Ctx, G, Language L, P, T, StringLiteral X, StringLiteral Y, Kinds...> scatter_widget(Scatter<X, Y, Kinds...> kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    assert(has_field(element, X) and has_field(element, Y), "Scatter names a field the elements do not have")
    let element_expr = vector_element(out.language, expr, index_value(out.language, out.elements.size()))
    let item = item_of(kind, element, out, element_expr, pending)
    return widget_class("Scatter"s, scatter_body(out.language, s(X), s(Y), item), "scatter"s)

fun<Ctx, G, Language L, P, T, Int M, StringLiteral X, StringLiteral Y, Kinds...> widget_of(Scatter<X, Y, Kinds...> kind, BoundedVector<T, M> value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let element : T
    return scatter_widget(kind, element, out, expr, pending)

fun<Ctx, G, Language L, P, T, StringLiteral X, StringLiteral Y, Kinds...> widget_of(Scatter<X, Y, Kinds...> kind, Vector<T> value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let element : T
    return scatter_widget(kind, element, out, expr, pending)

fun<Ctx, G, Language L, P, T, Int N, StringLiteral X, StringLiteral Y, Kinds...> widget_of(Scatter<X, Y, Kinds...> kind, T[N] value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return scatter_widget(kind, value[0], out, expr, pending)
