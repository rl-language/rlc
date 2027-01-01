# Goes through the scene of a game and writes a class for each distinct widget.
#
# Each widget decides here what its class says: its children and the fields
# each child receives, the color of a square, the text of a label. `ui.emitter`
# writes that in the language of the interface. What the widgets write is in
# `ui.emit_shown`, `ui.emit_parts`, `ui.emit_actions` and `ui.emit_animations`.
#
# A class is declared once for each distinct body. Two places of the scene
# that produce the same body share it, so the squares of a board are one
# class, while a square that is clickable differs from one that is not.
#
# A widget is built with indices, the positions of the elements of the
# enclosing collections, outermost first. The PathIndex<Int, N> that a
# simulation_events rule captures is the index N.

import string
import diagnostics
import collections.vector
import ui.scene
import ui.emitter
import ui.clicks
import ui.pending_events

# A widget T that shows a V, which can be written in the language L. `emit`
# returns its class.
trait<Language L, V, T> Emittable:
    fun<G, C, P> emit(Emitter<G, L> out, T widget, V value, Cursor<C, P> cursor) -> Emitted

# A widget that has its own events, as `Button` and `WithEvents`.
trait<T> HasEvents:
    fun<G, Language L> add_own_clicks(Emitter<G, L> out, T widget, Vector<ResolvedClick> clicks)

fun<G, Language L, StringLiteral Title, H...> add_own_clicks(Emitter<G, L> out, Button<Title, H...> widget, Vector<ResolvedClick> clicks):
    let handlers : Events<H...>
    append_clicks(out, handlers, clicks)

fun<G, Language L, K, H...> add_own_clicks(Emitter<G, L> out, WithEvents<K, H...> widget, Vector<ResolvedClick> clicks):
    let handlers : Events<H...>
    append_clicks(out, handlers, clicks)

# A widget T that can show a text that is empty. That has no width, so nobody can
# click it.
trait<T> CanShowEmptyText:
    fun shows_empty_text(T widget) -> Bool

fun<StringLiteral Title> shows_empty_text(Caption<Title> widget) -> Bool:
    return s(Title).size() == 0

fun<Sizes S, K> shows_empty_text(WithSizes<S, K> widget) -> Bool:
    return any_shows_empty_text(widget)

fun<Kinds...> shows_empty_text(Switch<Kinds...> widget) -> Bool:
    return any_shows_empty_text(widget)

fun<K, H...> shows_empty_text(WithEvents<K, H...> widget) -> Bool:
    return any_shows_empty_text(widget)

# Whether a widget in the fields of `widget` can show an empty text.
fun<K> any_shows_empty_text(K widget) -> Bool:
    for name, child of widget:
        if child is CanShowEmptyText:
            if shows_empty_text(child):
                return true
    return false

# Where a widget is: the path C of its value, how the language reads the value,
# and the events P of simulation_events that no widget around it took. Layout
# widgets pass it on unchanged. `code` is empty for a value that a click cannot read
# again, as that of an animation.
cls<C, P> Cursor:
    C path
    P handlers
    String code

# ---- the path of a value

# BoardSlots for Game.board.slots[i0][i1], the root type without fields
fun<G, Language L, P> path_name(Emitter<G, L> out, P path) -> String:
    let steps : steps_type(P)
    let result = ""s
    for name, step of steps:
        if step is FieldStep:
            result.append(camel_case(out, s(step_name(step))))
    if result.size() == 0:
        return short_name(out, type_name(type path_root(P)))
    return result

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

fun<G, Language L, C, P, F> at_field(Emitter<G, L> out, Cursor<C, P> cursor, F path, StringLiteral name) -> Cursor<F, P>:
    let child : Cursor<F, P>
    if cursor.code.size() != 0:
        child.code = cursor.code + "."s + member_name(out, name)
    return child

# ---- the events of the values

fun<G, Language L, V, T> enter_simulation(Emitter<G, L> out, V path, T value):
    let handlers : simulation_events(V)
    if !(handlers is Events<>):
        let match : EventMatch
        match.location = source_location(simulation_events(V))
        match.simulation = type_name(T)
        out.matches.append(match)

fun<G, Language L, V> leave_simulation(Emitter<G, L> out, V path):
    let handlers : simulation_events(V)
    if !(handlers is Events<>):
        let match = out.matches.back()
        if !match.found and !out.beside:
            error_at(match.location, "no clickable target for simulation events on "s + s(match.simulation))
        out.matches.drop_back(1)

# Appends the clicks of some events, one for each button.
fun<G, Language L, E> append_clicks(Emitter<G, L> out, E event, Vector<ResolvedClick> clicks):
    let i = clicks.size()
    if event is Event:
        add_clicks(out, event, clicks)
    while i < clicks.size():
        clicks.get(i).location = out.event_location
        let j = 0
        while j < i:
            if clicks.get(j).button == clicks.get(i).button and !clicks.get(i).alternative:
                error_at(out.event_location, "duplicate event for the same mouse button")
            j = j + 1
        i = i + 1

# Returns the clicks on a widget: those of its rules, its own, and those of the
# values that wait for a widget that is `Clickable`.
fun<G, Language L, K, P> widget_clicks(Emitter<G, L> out, K widget, P pending) -> Vector<ResolvedClick>:
    let clicks : Vector<ResolvedClick>
    if out.beside:
        return clicks
    let handlers : events(K)
    out.event_location = source_location(events(K))
    append_clicks(out, handlers, clicks)
    out.event_location = out.scene_location
    if widget is HasEvents:
        add_own_clicks(out, widget, clicks)
    if widget is Clickable:
        let i = out.matches.size()
        for field, event of pending:
            i = i - 1
            out.event_location = out.matches.get(i).location
            if out.matches.get(i).found:
                let message = "ambiguous clickable target for simulation events on "s + s(out.matches.get(i).simulation)
                message.append(": "s + s(out.matches.get(i).first) + " and "s + s(type_name(K)))
                error_at(out.event_location, message)
            out.matches.get(i).found = true
            out.matches.get(i).first = type_name(K)
            append_clicks(out, event, clicks)
        out.event_location = out.scene_location
    return clicks

# ---- traversal

# Writes the class of the widget that to_scene gives to a value.
fun<G, Language L, T, C, P> emit_value(Emitter<G, L> out, T value, Cursor<C, P> cursor) -> Emitted:
    let widget : value_widget(T, C)
    let previous = out.scene_location
    out.scene_location = source_location(to_scene(C))
    let made = emit_shown(out, widget, value, cursor)
    out.scene_location = previous
    out.event_location = previous
    return made

# Writes the class of a widget that shows a new value, whose events wait for a
# widget that takes them.
fun<G, Language L, K, V, C, P> emit_shown(Emitter<G, L> out, K widget, V value, Cursor<C, P> cursor) -> Emitted:
    enter_simulation(out, cursor.path, value)
    let active : Cursor<C, pending_events(C, P)>
    active.code = cursor.code
    let made = emit_widget(out, widget, value, active)
    leave_simulation(out, cursor.path)
    return made

# Writes the class of a widget with the clicks on it. Its name is made of its
# caption, or of the path it shows, and of its kind.
fun<G, Language L, K, V, C, P> emit_widget(Emitter<G, L> out, K widget, V value, Cursor<C, P> cursor) -> Emitted:
    let clicks = widget_clicks(out, widget, cursor.handlers)
    record_target(out, type_name(K), clicks)
    if widget is CanShowEmptyText:
        if clicks.size() != 0 and shows_empty_text(widget):
            error_at(out.event_location, "an empty Caption has no width, so it cannot be clicked: use a Square or a Filled, or Unseen if there is nothing to click")
    let rest : Cursor<C, child_events(K, P)>
    rest.code = cursor.code
    let made = emit_inside(out, widget, value, rest)
    if !made.pending:
        if clicks.size() != 0:
            error_at(out.scene_location, "a click needs a widget of its own, not "s + s(type_name(K)))
        return made
    add_click_methods(out, made, clicks)
    let name = path_name(out, cursor.path)
    if made.caption.size() != 0:
        name = camel_case(out, made.caption)
    let path = path_text(cursor.path)
    let result = declare(out, made, name + short_name(out, type_name(K)), path + ": "s + short_name(out, type_name(K)))
    if out.editor:
        # Attach the rule to this use, even when declare reused a class.
        let code = "_located("s + result.child.name + ", "s + quoted(out, path) + ", "s + quoted(out, out.scene_location)
        for click in clicks:
            if !click.alternative:
                let rule : Vector<String>
                rule.append(to_string(click.button))
                rule.append(quoted(out, click.location))
                code.append(", "s + tuple_code(out, rule))
        result.child.name = code + ")"s
    return result

# Writes the class of a widget without its clicks.
fun<G, Language L, K, V, C, P> emit_inside(Emitter<G, L> out, K widget, V value, Cursor<C, P> cursor) -> Emitted:
    if widget is Emittable<L, V>:
        return emit(out, widget, value, cursor)
    if out.only_checks:
        # it can have a `show` and no `emit`, and take the clicks in there
        let i = 0
        while i < out.matches.size():
            out.matches.get(i).found = true
            i = i + 1
        let unknown : Emitted
        unknown.pending = true
        return unknown
    error_at(out.scene_location, "no widget class for "s + s(type_name(K)) + " showing "s + s(type_name(V)))
    let nothing : Emitted
    return nothing

# Writes the class of a widget that shows a value that is not a part of the
# game, as an action.
fun<G, Language L, K, V> emit_alone(Emitter<G, L> out, K widget, V value, StringLiteral location) -> Child:
    let previous = out.scene_location
    out.scene_location = location
    let alone : Cursor<Path<V>, Events<>>
    let content = emit_widget(out, widget, value, alone).child
    out.scene_location = previous
    return content

# ---- children

# Returns the children, with attributes made distinct.
fun<G, Language L> children_of(Emitter<G, L> out, Vector<Emitted> widgets) -> Vector<Child>:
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

# Writes the classes of the widgets in the fields of `widget`, which show the
# same value, and returns them.
fun<G, Language L, K, V, C, P> widgets_in(Emitter<G, L> out, K widget, V value, Cursor<C, P> cursor) -> Vector<Child>:
    let widgets : Vector<Emitted>
    for name, child of widget:
        if child is Drawable:
            widgets.append(emit_widget(out, child, value, cursor))
    return children_of(out, widgets)

# Adds to a class the widgets in the fields of `widget`.
fun<G, Language L, K, V, C, P> add_widgets_in(Emitter<G, L> out, Emitted made, K widget, V value, Cursor<C, P> cursor):
    add_children(out, made, widgets_in(out, widget, value, cursor))
