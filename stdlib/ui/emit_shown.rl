# What the widgets that show a single value write: texts, shapes and pictures.

import ui.emittable

fun<G, Language L, V, C, P, Text T> emit(Emitter<G, L> out, Label<T> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Label", "label")
    let shown = "value"s
    if s(T.method) != "":
        export_always(T.method)
        shown = "value."s + member_name(out, T.method) + "()"s
    else if is_bounded_number(value):
        shown = "value.value"s
    if shown == "value" and s(T.prefix) == "" and s(T.suffix) == "":
        return made
    let code = quoted(out, T.prefix) + " + as_text("s + shown + ")"s
    if s(T.method) == "" or s(T.suffix) != "":
        code.append(" + "s + quoted(out, T.suffix))
    add_method(out, made, "text", "value", code)
    return made

fun<G, Language L, V, C, P, Int Width> emit(Emitter<G, L> out, Paragraph<Width> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Paragraph", "paragraph")
    add_field(out, made, "width", to_string(Width))
    return made

fun<G, Language L, V, C, P> emit(Emitter<G, L> out, EnumLabel widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "EnumLabel", "label")
    add_field(out, made, "names", texts_code(out, enum_names(value)))
    made.caption = short_name(out, type_name(V))
    return made

fun<G, Language L, V, C, P, Style S> emit(Emitter<G, L> out, Square<S> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Square", "square")
    if s(S.text) != "":
        add_field(out, made, "text", quoted(out, S.text))
    if color_code(out, S.color) != either(out, "None", "null"):
        add_field(out, made, "color", color_code(out, S.color))
    return made

fun<G, Language L, V, C, P, StringLiteral Title> emit(Emitter<G, L> out, Caption<Title> widget, V value, Cursor<C, P> cursor) -> Emitted:
    return caption_class(out, s(Title))

# Starts the class of a fixed text.
fun<G, Language L> caption_class(Emitter<G, L> out, String title) -> Emitted:
    let made = widget_class(out, "Caption", "caption")
    add_field(out, made, "title", quoted(out, title))
    made.caption = title
    return made

fun<G, Language L, V, C, P> emit(Emitter<G, L> out, Unseen widget, V value, Cursor<C, P> cursor) -> Emitted:
    return widget_class(out, "Unseen", "unseen")

# Adds how a circle is drawn.
fun<G, Language L> add_circle(Emitter<G, L> out, Emitted made, Circle circle):
    add_field(out, made, "radius", to_string(circle.radius))
    add_field(out, made, "width", to_string(circle.width))
    add_field(out, made, "color", color_code(out, circle.color))

fun<G, Language L, V, C, P, Circle Drawn> emit(Emitter<G, L> out, Ring<Drawn> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Ring", "ring")
    add_circle(out, made, Drawn)
    return made

# Adds the second color of a background and its shadow, when it has them.
fun<G, Language L> add_depth(Emitter<G, L> out, Emitted made, Color fade, Int shadow):
    if color_code(out, fade) != either(out, "None", "null"):
        add_field(out, made, "fade", color_code(out, fade))
    if shadow != 0:
        add_field(out, made, "shadow", to_string(shadow))

# Adds the size of a widget in pixels.
fun<G, Language L> add_size(Emitter<G, L> out, Emitted made, Int width, Int height):
    add_field(out, made, "size", pair_code(out, to_string(width), to_string(height)))

fun<G, Language L, V, C, P, Rectangle R> emit(Emitter<G, L> out, Filled<R> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Filled", "filled")
    add_size(out, made, R.width, R.height)
    add_field(out, made, "color", color_code(out, R.color))
    if R.radius != 0:
        add_field(out, made, "radius", to_string(R.radius))
    add_depth(out, made, R.fade, R.shadow)
    return made

fun<G, Language L, V, C, P, StringLiteral File, Int Width, Int Height> emit(Emitter<G, L> out, Picture<File, Width, Height> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Picture", "picture")
    add_field(out, made, "file", quoted(out, File))
    add_size(out, made, Width, Height)
    return made

fun<G, Language L, V, C, P, StringLiteral Pattern, Int Width, Int Height> emit(Emitter<G, L> out, PictureOf<Pattern, Width, Height> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "PictureOf", "picture")
    add_field(out, made, "file", quoted(out, Pattern))
    add_size(out, made, Width, Height)
    let names = enum_names(value)
    if names.size() != 0:
        add_field(out, made, "names", texts_code(out, names))
    return made
