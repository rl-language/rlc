# What the widgets of animations write.

import ui.emittable
import ui.emit_shown

# Returns the wrapper field name after checking the path and its pixel type.
fun<G, Language L, V, Q> pixel_field(Emitter<G, L> out, V value, Q selector) -> String:
    let wanted = field_of(value, selector, out.scene_location)
    let paths : paths_type(Path<V>)
    for name, field, path of value, paths:
        if path is Q:
            if is_pixel(field):
                return quoted(out, member_name(out, name))
    error_at(out.scene_location, s(type_name(V)) + " has no field "s + s(wanted) + " of a class with Int fields x and y"s)
    return ""s

fun<G, Language L, V, C, P, A, Function F> emit(Emitter<G, L> out, Animation<A, F> widget, V value, Cursor<C, P> cursor) -> Emitted:
    if !animates(F, G, A):
        error_at(out.scene_location, s(function_name(F)) + " must take "s + s(type_name(G)) + " and "s + s(type_name(A)))
    let shown : animated_value(function_result(F))
    let alone : Cursor<Path<animated_value(function_result(F))>, Events<>>
    let item = emit_value(out, shown, alone).child
    let made = widget_class(out, "Animation", "animation")
    add_field(out, made, "before", quoted(out, class_name(out, type_name(A))))
    add_field(out, made, "function", called(out, function_name(F), function_is_member(F)))
    if !(shown is function_result(F)):
        add_field(out, made, "many", bool_code(out, true))
    add_field(out, made, "item", child_code(out, item))
    made.caption = s(function_name(F))
    return made

fun<G, Language L, V, C, P, Int Milliseconds, K> emit(Emitter<G, L> out, Lasts<Milliseconds, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    if Milliseconds <= 0:
        error_at(out.scene_location, "Lasts takes more than 0 milliseconds"s)
    let made = widget_class(out, "Lasts", "lasts")
    add_field(out, made, "milliseconds", to_string(Milliseconds))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, Int Milliseconds, K> emit(Emitter<G, L> out, Delayed<Milliseconds, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Delayed", "delayed")
    add_field(out, made, "milliseconds", to_string(Milliseconds))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, Start, End, K> emit(Emitter<G, L> out, Travels<Start, End, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let start_path : Start
    let end_path : End
    let made = widget_class(out, "Travels", "travels")
    add_field(out, made, "start", pixel_field(out, value, start_path))
    add_field(out, made, "end", pixel_field(out, value, end_path))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, At, Int Pixels, K> emit(Emitter<G, L> out, Rises<At, Pixels, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let at_path : At
    let made = widget_class(out, "Rises", "rises")
    add_field(out, made, "start", pixel_field(out, value, at_path))
    add_field(out, made, "pixels", to_string(Pixels))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, Function F, K> emit(Emitter<G, L> out, Follows<F, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let position : function_result(F)
    if !asks_about(F, V) or !asks_viewer(F) or !is_pixel(position):
        error_at(out.scene_location, s(function_name(F)) + " must return a class with Int fields x and y and take "s + s(type_name(V)) + ", Int"s)
    let made = widget_class(out, "Follows", "follows")
    add_field(out, made, "function", called(out, function_name(F), function_is_member(F)))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, At, Circle Drawn> emit(Emitter<G, L> out, Expands<At, Drawn> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let at_path : At
    let made = widget_class(out, "Expands", "expands")
    add_field(out, made, "start", pixel_field(out, value, at_path))
    add_circle(out, made, Drawn)
    return made
