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
    # what each name was made from, to number the next one
    Vector<String> suggestions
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
    while i < text.size() and text.get(i) != '<' and text.get(i) != '[':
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
        return short_name(type_name(type path_root(P)))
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
# choice_value is the value of a free argument that a target of ActionSpots
# stands for. asking_body is a widget that shows its children by what a
# function returns for the value, or for the whole game. face_body is a
# button showing content, a widget that receives action, whose argument field
# has the value of the button when field is not empty.
trait<L> Language:
    fun root_value(L language) -> String
    fun index_value(L language, Int position) -> String
    fun array_element(L language, String array, String index) -> String
    fun vector_element(L language, String vector, String index) -> String
    fun read_number(L language, String value) -> String
    fun class_text(L language, String name, String base, String doc, String body) -> String
    fun class_separator(L language) -> String
    fun module_text(L language, String declared, Child root, String theme) -> String
    fun theme_body(L language, Colors colors) -> String
    fun label_body(L language, String source, StringLiteral prefix, StringLiteral method, StringLiteral suffix) -> String
    fun paragraph_body(L language, Int width) -> String
    fun cell_body(L language, Vector<Face> faces, Int first) -> String
    fun button_body(L language, String title) -> String
    fun enum_body(L language, Vector<String> names) -> String
    fun container_body(L language, Vector<Child> children) -> String
    fun titled_body(L language, String title, Child child) -> String
    fun tooltip_body(L language, String name, Vector<Child> children) -> String
    fun styled_body(L language, Sizes sizes, Vector<Child> children) -> String
    fun boxed_body(L language, Area area, Vector<Child> children) -> String
    fun result_body(L language, String name, Vector<String> arguments, Vector<Child> children) -> String
    fun grid_body(L language, Int columns, Int count, Child item) -> String
    fun list_body(L language, Child item) -> String
    fun scatter_body(L language, String x, String y, Child item) -> String
    fun click_body(L language, ResolvedClick click, Vector<String> arguments, Vector<Bool> optional) -> String
    fun clicks_body(L language, Vector<Int> buttons, Vector<String> clicks) -> String
    fun first_legal_body(L language, Vector<Int> buttons, Vector<String> clicks) -> String
    fun selection_method(L language, String name, String value) -> String
    fun selection_value(L language, String name) -> String
    fun function_call(L language, String name, Vector<String> arguments) -> String
    fun pixel_call(L language, String name, Vector<String> arguments) -> String
    fun pair(L language, String x, String y) -> String
    fun viewer_value(L language) -> String
    fun choice_value(L language, Int position) -> String
    fun ring_body(L language, Circle circle) -> String
    fun filled_body(L language, Rectangle rectangle) -> String
    fun picture_body(L language, StringLiteral file, Int width, Int height, Vector<String> names) -> String
    fun wrap_body(L language, Int width, Vector<Child> children) -> String
    fun asking_body(L language, StringLiteral function, Bool whole_game, Bool viewer, Vector<Child> children) -> String
    fun disc_body(L language, Circle circle, StringLiteral function, Bool whole_game, Bool viewer, Vector<Child> children) -> String
    fun polygon_body(L language, Stroke stroke, StringLiteral function, Bool whole_game, Bool viewer, Vector<Child> children) -> String
    fun placed_body(L language, Bool stack, String position, Child item) -> String
    fun animation_body(L language, String action, StringLiteral function, Bool many, Child item) -> String
    fun timed_body(L language, Int milliseconds, Vector<Child> children) -> String
    fun travels_body(L language, StringLiteral start, StringLiteral end, Vector<Child> children) -> String
    fun rises_body(L language, StringLiteral at, Int pixels, Vector<Child> children) -> String
    fun follows_body(L language, StringLiteral function, Vector<Child> children) -> String
    fun expands_body(L language, StringLiteral at, Circle circle) -> String
    fun spots_body(L language, String action, Vector<Int> lows, Vector<Int> highs, Child item) -> String
    fun spot_body(L language, String position, Child content) -> String
    fun face_body(L language, Child content, StringLiteral action, String field, ArgumentBounds bounds, Int value) -> String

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
    # the classes suggested with this name before have the numbers up to n
    let n = 1
    for asked in out.suggestions:
        n = n + int(asked == suggested)
    out.suggestions.append(suggested)
    let name = suggested
    if n != 1:
        name = suggested + to_string(n)
    while named(out, name):
        n = n + 1
        name = suggested + to_string(n)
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
    let theme : to_theme(T)
    return module_text(language, out.module, scene.child, theme_of(language, theme))

trait<L, K> ThemeKind:
    fun theme_text(K theme, L language) -> String

fun<Language L, K> theme_of(L language, K theme) -> String:
    if theme is ThemeKind<L>:
        return theme_text(theme, language)
    return ""s

fun<Language L, Colors C> theme_text(Theme<C> theme, L language) -> String:
    return trimmed(theme_body(language, C))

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
        else if term.position == -5:
            code.append(choice_value(out.language, term.constant))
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
    let alternatives = false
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
        if click.select and click.button != 0 and selection.size() == 0:
            selection = selection_method(out.language, s(click.name), arguments.get(0))
        if click.alternative:
            alternatives = true
        else:
            buttons.append(click.button)
        bodies.append(click_body(out.language, click, arguments, optional))
        i = i + 1
    let text = ""s
    if alternatives:
        text = trimmed(first_legal_body(out.language, buttons, bodies))
    else:
        text = trimmed(clicks_body(out.language, buttons, bodies))
    if selection.size() != 0:
        text.append("\n\n"s + trimmed(selection))
    return text

# a call of the helper of the runtimes with the function name of the game,
# which a string literal of the language gives
fun named_call(String helper, String name, Vector<String> arguments) -> String:
    let code = helper + "(state, "s + name
    for argument in arguments:
        code.append(", "s + argument)
    code.append(")")
    return code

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
    let source = "value"s
    if value is UIBounded:
        if s(T.method) == "":
            source = "value.value"s
    return widget_class("Label"s, label_body(out.language, source, T.prefix, T.method, T.suffix), "label"s)

fun<Int Width, V, G, Language L, P> widget_of(Paragraph<Width> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    return widget_class("Paragraph"s, paragraph_body(out.language, Width), "paragraph"s)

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
    let doc = "a button of "s + s(type_name(A))
    let path : Path<A>
    append_buttons(out, action, path, doc, widgets)

fun<G, Language L, A, C> append_buttons(Emitter<G, L> out, A action, C path, String doc, Vector<Emitted> widgets):
    let face : button_face(C)
    let content : Child
    if !(face is ActionTitle):
        content = action_widget(face, action, out, source_location(button_face(C)))
    for button in action_buttons(out.scope, action):
        let clicks : Vector<ResolvedClick>
        clicks.append(button.click)
        if face is ActionTitle:
            widgets.append(button_class(out, button.title, clicks, doc))
        else:
            let field = ""s
            let bounds : ArgumentBounds
            let value = 0
            if button.chosen != -1:
                field = button.click.paths.get(button.chosen)
                bounds = button.click.bounds.get(button.chosen)
                value = button.click.arguments.get(button.chosen).terms.get(0).constant
            let body = trimmed(face_body(out.language, content, button.click.name, field, bounds, value))
            let widget = widget_class("FaceButton"s, body + "\n\n"s + clicks_of(out, clicks), snake_case(button.title))
            widgets.append(declare(out, widget, camel_case(button.title) + "Button"s, doc))

# The widget of kind showing action. Errors in it point at location.
fun<K, A, G, Language L> action_widget(K kind, A action, Emitter<G, L> out, StringLiteral location) -> Child:
    let previous = out.scope.scene_location
    out.scope.scene_location = location
    let alone : Cursor<Path<A>, Events<>>
    let content = class_kind(kind, action, out, ""s, alone).child
    out.scope.scene_location = previous
    return content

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

# ---- pixels that functions of the game give

# the arguments of a function, with the viewer after them when it takes it
fun<Language L> with_viewer(L language, Vector<String> arguments, Bool viewer) -> Vector<String>:
    let given = arguments
    if viewer:
        given.append(viewer_value(language))
    return given

# the pixel that X and Y give from the game and arguments
fun<G, Language L, Function X, Function Y> position_code(Emitter<G, L> out, Call<X> x, Call<Y> y, Vector<String> arguments) -> String:
    let count = arguments.size()
    let across = with_viewer(out.language, arguments, check_position(out.scope, x, count))
    let down = with_viewer(out.language, arguments, check_position(out.scope, y, count))
    return pair(out.language, function_call(out.language, s(function_name(X)), across), function_call(out.language, s(function_name(Y)), down))

# the pixel that F gives from the game and arguments
fun<G, Language L, Function F> position_code(Emitter<G, L> out, Call<F> position, Vector<String> arguments) -> String:
    let given = with_viewer(out.language, arguments, check_pixel(out.scope, position, arguments.size()))
    return pixel_call(out.language, s(function_name(F)), given)

# what the functions of a Placed take after the game: the index of the
# element, after those of the enclosing collections when kind has EveryIndex
fun<K, G, Language L> element_arguments(K kind, Emitter<G, L> out) -> Vector<String>:
    let arguments : Vector<String>
    for name, child of kind:
        if child is EveryIndex:
            let i = 0
            while i < out.elements.size():
                arguments.append(index_value(out.language, i))
                i = i + 1
    arguments.append("i"s)
    return arguments

fun<G, Language L> click_arguments(Emitter<G, L> out, ResolvedClick click) -> Vector<String>:
    let arguments : Vector<String>
    let i = 0
    while i < click.arguments.size():
        arguments.append(argument(out, click.location, click.arguments.get(i)))
        i = i + 1
    return arguments

fun<V, G, Language L, P, A, Function X, Function Y, K> widget_of(ActionSpots<A, X, Y, K> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    let values = action_values(out.scope, kind.action)
    let x : Call<X>
    let y : Call<Y>
    let position = position_code(out, x, y, click_arguments(out, values.click))
    return spots_widget(out, kind.action, kind.child, values, position)

fun<V, G, Language L, P, A, Function F, K> widget_of(ActionSpotsAt<A, F, K> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    let values = action_values(out.scope, kind.action)
    let where : Call<F>
    let position = position_code(out, where, click_arguments(out, values.click))
    return spots_widget(out, kind.action, kind.child, values, position)

fun<G, Language L, A, K> spots_widget(Emitter<G, L> out, A action, K kind, ActionValues values, String position) -> Emitted:
    let click = values.click
    let content = action_widget(kind, action, out, out.scope.scene_location)
    let body = trimmed(spot_body(out.language, position, content))
    let clicks : Vector<ResolvedClick>
    clicks.append(click)
    let title = action_title(type_name(A), type_name(G))
    let spot = widget_class("Spot"s, body + "\n\n"s + clicks_of(out, clicks), "item"s)
    spot = declare(out, spot, camel_case(title) + "Spot"s, "a legal "s + s(type_name(A)))
    let widget = widget_class("Spots"s, spots_body(out.language, s(type_name(A)), values.lows, values.highs, spot.child), "spots"s)
    widget.caption = title
    return widget

fun<StringLiteral Title, V, G, Language L, P> widget_of(Caption<Title> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    let widget = widget_class("Caption"s, button_body(out.language, s(Title)), "caption"s)
    widget.caption = s(Title)
    return widget

fun<V, G, Language L, P> widget_of(Unseen kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    return widget_class("Unseen"s, ""s, "unseen"s)

fun<Circle C, V, G, Language L, P> widget_of(Ring<C> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    return widget_class("Ring"s, ring_body(out.language, C), "ring"s)

fun<Rectangle R, V, G, Language L, P> widget_of(Filled<R> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    return widget_class("Filled"s, filled_body(out.language, R), "filled"s)

fun<StringLiteral File, Int Width, Int Height, V, G, Language L, P> widget_of(Picture<File, Width, Height> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    let names : Vector<String>
    return widget_class("Picture"s, picture_body(out.language, File, Width, Height, names), "picture"s)

fun<StringLiteral Pattern, Int Width, Int Height, V, G, Language L, P> widget_of(PictureOf<Pattern, Width, Height> kind, V value, Emitter<G, L> out, String expr, P pending) -> Emitted:
    return widget_class("PictureOf"s, picture_body(out.language, Pattern, Width, Height, enum_names(value)), "picture"s)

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

fun<Ctx, V, G, Language L, P, Int Width, Kinds...> widget_of(Wrap<Width, Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return widget_class("Wrap"s, wrap_body(out.language, Width, kinds_of(kind, value, out, expr, pending)), "wrap"s)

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

fun<Ctx, V, G, Language L, P, Area A, K> widget_of(Boxed<A, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return widget_class("Boxed"s, boxed_body(out.language, A, kinds_of(kind, value, out, expr, pending)), "boxed"s)

fun<Ctx, V, G, Language L, P, K> widget_of(Framed<K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return widget_class("Framed"s, container_body(out.language, kinds_of(kind, value, out, expr, pending)), "framed"s)

fun<Ctx, V, G, Language L, P, K> widget_of(Unmarked<K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return widget_class("Unmarked"s, container_body(out.language, kinds_of(kind, value, out, expr, pending)), "unmarked"s)

fun<Ctx, V, G, Language L, P, StringLiteral Name, K> widget_of(Tooltip<Name, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return widget_class("Tooltip"s, tooltip_body(out.language, s(Name), kinds_of(kind, value, out, expr, pending)), "tooltip"s)

fun<Ctx, V, G, Language L, P, K, Handlers...> widget_of(WithEvents<K, Handlers...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return class_child(kind.child, value, out, expr, pending)

# ---- children shown by what a function returns, and to one player

# whether F takes the whole game instead of the shown value
fun<G, Language L, V, Function F> asks_game(Emitter<G, L> out, V value, Call<F> asked) -> Bool:
    if asks_about(F, V):
        return false
    if !asks_about(F, G):
        let message = s(function_name(F)) + " must take only "s + s(type_name(G))
        if !(value is G):
            message.append(" or "s + s(type_name(V)))
        error_at(out.scope.scene_location, message)
    return true

# the children of a kind that shows the first or the second
fun<G, Language L> one_or_other(Emitter<G, L> out, StringLiteral name, Vector<Child> children) -> Vector<Child>:
    if children.size() > 2:
        error_at(out.scope.scene_location, s(name) + " takes one kind and the one to show otherwise, received "s + to_string(children.size()) + " kinds"s)
    return children

fun<Ctx, V, G, Language L, P, Function F, K, Otherwise...> widget_of(When<F, K, Otherwise...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    if !returns_bool(F):
        error_at(out.scope.scene_location, s(function_name(F)) + " must return Bool"s)
    let asked : Call<F>
    let whole_game = asks_game(out, value, asked)
    let children = one_or_other(out, "When", kinds_of(kind, value, out, expr, pending))
    return widget_class("When"s, asking_body(out.language, function_name(F), whole_game, asks_viewer(F), children), "when"s)

fun<Ctx, V, G, Language L, P, K, Otherwise...> widget_of(OwnerOnly<K, Otherwise...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    if !has_field(value, "owner"):
        error_at(out.scope.scene_location, s(type_name(V)) + " has no field named owner"s)
    return widget_class("OwnerOnly"s, container_body(out.language, one_or_other(out, "OwnerOnly", kinds_of(kind, value, out, expr, pending))), "owned"s)

fun<Ctx, V, G, Language L, P, Function F, K> widget_of(Computed<F, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let asked : Call<F>
    let whole_game = asks_game(out, value, asked)
    let result : function_result(F)
    let detached : Cursor<Path<function_result(F)>, P>
    let widgets : Vector<Emitted>
    widgets.append(class_kind(kind.child, result, out, ""s, detached))
    return widget_class("Computed"s, asking_body(out.language, function_name(F), whole_game, asks_viewer(F), children_of(widgets)), "computed"s)

fun<Ctx, V, G, Language L, P, Function F, K, Args...> widget_of(ComputedFor<F, K, Args...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let location = out.scope.scene_location
    out.scope.event_location = location
    let arguments : Vector<String>
    for name, given of kind:
        if s(name) != "child"s:
            let term : BindingExpression
            resolve_argument(out.scope, function_name(F), given, term)
            arguments.append(argument(out, location, term))
    if arity_after_game(F, G) != arguments.size():
        signature_error(out.scope, function_name(F), "what is shown", arguments.size())
    let result : function_result(F)
    let detached : Cursor<Path<function_result(F)>, P>
    let widgets : Vector<Emitted>
    widgets.append(class_kind(kind.child, result, out, ""s, detached))
    return widget_class("ComputedFor"s, result_body(out.language, s(function_name(F)), arguments, children_of(widgets)), "computed"s)

fun<Ctx, V, G, Language L, P, Function F, Circle C, K> widget_of(Disc<F, C, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    if !returns_int(F):
        error_at(out.scope.scene_location, s(function_name(F)) + " must return Int, the radius of a Disc"s)
    if C.radius != 0:
        error_at(out.scope.scene_location, "the radius of a Disc is what "s + s(function_name(F)) + " returns, leave it out of the Circle"s)
    let asked : Call<F>
    let whole_game = asks_game(out, value, asked)
    let children = kinds_of(kind, value, out, expr, pending)
    return widget_class("Disc"s, disc_body(out.language, C, function_name(F), whole_game, asks_viewer(F), children), "disc"s)

fun<Ctx, V, G, Language L, P, Function F, Stroke S> widget_of(Polygon<F, S> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let corner : scene_element(function_result(F))
    let coordinates = 0
    for field in number_fields(corner):
        if field == "x"s or field == "y"s:
            coordinates = coordinates + 1
    if coordinates != 2:
        error_at(out.scope.scene_location, s(function_name(F)) + " must return the corners of a Polygon, of a class with Int fields x and y"s)
    let asked : Call<F>
    let whole_game = asks_game(out, value, asked)
    let children : Vector<Child>
    return widget_class("Polygon"s, polygon_body(out.language, S, function_name(F), whole_game, asks_viewer(F), children), "polygon"s)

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
        else if !(child is StackAtPoint):
            if !(child is EveryIndex):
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

fun<Ctx, G, Language L, P, V, Kinds...> widget_of(List<Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let element : scene_element(V)
    return list_widget(kind, element, out, expr, pending)

fun<Ctx, G, Language L, P, T, StringLiteral X, StringLiteral Y, Kinds...> scatter_widget(Scatter<X, Y, Kinds...> kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    assert(has_field(element, X) and has_field(element, Y), "Scatter names a field the elements do not have")
    let element_expr = vector_element(out.language, expr, index_value(out.language, out.elements.size()))
    let item = item_of(kind, element, out, element_expr, pending)
    return widget_class("Scatter"s, scatter_body(out.language, s(X), s(Y), item), "scatter"s)

fun<Ctx, G, Language L, P, V, StringLiteral X, StringLiteral Y, Kinds...> widget_of(Scatter<X, Y, Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let element : scene_element(V)
    return scatter_widget(kind, element, out, expr, pending)

fun<Ctx, G, Language L, P, T, Function X, Function Y, Kinds...> placed_widget(Placed<X, Y, Kinds...> kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let x : Call<X>
    let y : Call<Y>
    return elements_at(kind, element, position_code(out, x, y, element_arguments(kind, out)), out, expr, pending)

fun<Ctx, G, Language L, P, T, Function F, Kinds...> placed_widget(PlacedAt<F, Kinds...> kind, T element, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let where : Call<F>
    return elements_at(kind, element, position_code(out, where, element_arguments(kind, out)), out, expr, pending)

fun<Ctx, G, Language L, P, K, T> elements_at(K kind, T element, String position, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let element_expr = vector_element(out.language, expr, index_value(out.language, out.elements.size()))
    let item = item_of(kind, element, out, element_expr, pending)
    let stack = false
    for name, child of kind:
        if child is StackAtPoint:
            stack = true
    return widget_class("Placed"s, placed_body(out.language, stack, position, item), "placed"s)

fun<Ctx, G, Language L, P, V, Function X, Function Y, Kinds...> widget_of(Placed<X, Y, Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let element : scene_element(V)
    return placed_widget(kind, element, out, expr, pending)

fun<Ctx, G, Language L, P, V, Function F, Kinds...> widget_of(PlacedAt<F, Kinds...> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let element : scene_element(V)
    return placed_widget(kind, element, out, expr, pending)

# ---- animations

# whether F takes the game G and then the action A
fun animates(type F, type G, type A) -> Bool:
    let count = 0
    for T in function_inputs(F):
        if count == 0:
            if !(T is G):
                return false
        else:
            if !(T is A):
                return false
        count = count + 1
    return count == 2

# whether value has Int fields x and y
fun<T> is_pixel(T value) -> Bool:
    let coordinates = 0
    for field in number_fields(value):
        if field == "x"s or field == "y"s:
            coordinates = coordinates + 1
    return coordinates == 2

# reports a field named wanted that is missing from value or is not a pixel
fun<G, Language L, V> check_pixel_field(Emitter<G, L> out, V value, StringLiteral wanted):
    if is_class(V):
        for name, field of value:
            if s(name) == s(wanted):
                if is_pixel(field):
                    return
    error_at(out.scope.scene_location, s(type_name(V)) + " has no field "s + s(wanted) + " of a class with Int fields x and y"s)

fun<Ctx, V, G, Language L, P, A, Function F> widget_of(Animation<A, F> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    if !animates(F, G, A):
        error_at(out.scope.scene_location, s(function_name(F)) + " must take "s + s(type_name(G)) + " and "s + s(type_name(A)))
    let shown : animated_value(function_result(F))
    let detached : Cursor<Path<animated_value(function_result(F))>, Events<>>
    let item = class_widget(shown, out, ""s, detached).child
    let many = !(shown is function_result(F))
    let widget = widget_class("Animation"s, animation_body(out.language, s(type_name(A)), function_name(F), many, item), "animation"s)
    widget.caption = s(function_name(F))
    return widget

fun<Ctx, V, G, Language L, P, Int Milliseconds, K> widget_of(Lasts<Milliseconds, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    if Milliseconds <= 0:
        error_at(out.scope.scene_location, "Lasts takes more than 0 milliseconds"s)
    return widget_class("Lasts"s, timed_body(out.language, Milliseconds, kinds_of(kind, value, out, expr, pending)), "lasts"s)

fun<Ctx, V, G, Language L, P, Int Milliseconds, K> widget_of(Delayed<Milliseconds, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    return widget_class("Delayed"s, timed_body(out.language, Milliseconds, kinds_of(kind, value, out, expr, pending)), "delayed"s)

fun<Ctx, V, G, Language L, P, StringLiteral Start, StringLiteral End, K> widget_of(Travels<Start, End, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    check_pixel_field(out, value, Start)
    check_pixel_field(out, value, End)
    return widget_class("Travels"s, travels_body(out.language, Start, End, kinds_of(kind, value, out, expr, pending)), "travels"s)

fun<Ctx, V, G, Language L, P, StringLiteral At, Int Pixels, K> widget_of(Rises<At, Pixels, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    check_pixel_field(out, value, At)
    return widget_class("Rises"s, rises_body(out.language, At, Pixels, kinds_of(kind, value, out, expr, pending)), "rises"s)

fun<Ctx, V, G, Language L, P, Function F, K> widget_of(Follows<F, K> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    let position : function_result(F)
    if !asks_about(F, V) or !asks_viewer(F) or !is_pixel(position):
        error_at(out.scope.scene_location, s(function_name(F)) + " must return a class with Int fields x and y and take "s + s(type_name(V)) + ", Int"s)
    return widget_class("Follows"s, follows_body(out.language, function_name(F), kinds_of(kind, value, out, expr, pending)), "follows"s)

fun<Ctx, V, G, Language L, P, StringLiteral At, Circle C> widget_of(Expands<At, C> kind, V value, Emitter<G, L> out, String expr, Cursor<Ctx, P> pending) -> Emitted:
    check_pixel_field(out, value, At)
    return widget_class("Expands"s, expands_body(out.language, At, C), "expands"s)
