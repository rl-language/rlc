# What the widgets that arrange others write: rows and columns, fields,
# collections, and those that show something part of the time.

import ui.emittable
import ui.emit_shown
import ui.signatures

# ---- layout

fun<G, Language L, V, C, P, Kinds...> emit(Emitter<G, L> out, Column<Kinds...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Column", "column")
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, Kinds...> emit(Emitter<G, L> out, Row<Kinds...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Row", "row")
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, Kinds...> emit(Emitter<G, L> out, Layers<Kinds...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Layers", "layers")
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, K> emit(Emitter<G, L> out, Framed<K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Framed", "framed")
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, K> emit(Emitter<G, L> out, Unmarked<K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Unmarked", "unmarked")
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, K> emit(Emitter<G, L> out, InputBlocking<K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "InputBlocking", "input_blocking")
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, Int Width, Kinds...> emit(Emitter<G, L> out, Wrap<Width, Kinds...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Wrap", "wrap")
    add_field(out, made, "width", to_string(Width))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, StringLiteral Title, K> emit(Emitter<G, L> out, Titled<Title, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    return titled_class(out, s(Title), emit_widget(out, widget.child, value, cursor).child)

# Starts the class of a widget with a text before it.
fun<G, Language L> titled_class(Emitter<G, L> out, String title, Child child) -> Emitted:
    let made = widget_class(out, "Titled", snake_case(out, title))
    add_field(out, made, "title", quoted(out, title))
    add_field(out, made, "child", child_code(out, child))
    made.caption = title
    return made

# Adds a size that is not that of the theme.
fun<G, Language L> add_pixels(Emitter<G, L> out, Vector<String> entries, StringLiteral name, Size given):
    if given is Int:
        add_entry(out, entries, name, to_string(given))

fun<G, Language L, V, C, P, Sizes S, K> emit(Emitter<G, L> out, WithSizes<S, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "WithSizes", "with_sizes")
    let entries : Vector<String>
    add_pixels(out, entries, "square_size", S.square)
    add_pixels(out, entries, "font_size", S.font)
    add_pixels(out, entries, "gap", S.gap)
    if s(S.font_name) != "":
        add_entry(out, entries, "font_name", quoted(out, S.font_name))
    if as_int(S.weight) != as_int(Weight::theme):
        add_entry(out, entries, "bold", bool_code(out, as_int(S.weight) == as_int(Weight::bold)))
    add_color(out, entries, "text", S.color)
    add_field(out, made, "style", dictionary_code(out, entries))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, Buttons B, K> emit(Emitter<G, L> out, WithButtons<B, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "WithButtons", "with_buttons")
    let entries : Vector<String>
    add_color(out, entries, "button", B.color)
    add_color(out, entries, "button_fade", B.fade)
    add_pixels(out, entries, "button_radius", B.radius)
    add_pixels(out, entries, "button_shadow", B.shadow)
    add_pixels(out, entries, "padding", B.padding)
    add_field(out, made, "style", dictionary_code(out, entries))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, Area A, K> emit(Emitter<G, L> out, Boxed<A, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Boxed", "boxed")
    add_size(out, made, A.width, A.height)
    add_field(out, made, "padding", to_string(A.padding))
    add_field(out, made, "radius", to_string(A.radius))
    add_field(out, made, "color", color_code(out, A.color))
    add_field(out, made, "border", color_code(out, A.border))
    add_field(out, made, "centered", bool_code(out, A.centered))
    add_depth(out, made, A.fade, A.shadow)
    # a box without widgets has its size, and one whose widgets are all hidden does not show
    if !(widget.child is Unseen):
        add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, StringLiteral Name, K> emit(Emitter<G, L> out, Tooltip<Name, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Tooltip", "tooltip")
    add_field(out, made, "selection", quoted(out, Name))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, K, Tip> emit(Emitter<G, L> out, WithTooltip<K, Tip> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "WithTooltip", "with_tooltip")
    let widgets : Vector<Emitted>
    widgets.append(emit_widget(out, widget.child, value, cursor))
    let around = out.beside
    out.beside = true
    widgets.append(emit_widget(out, widget.tip, value, cursor))
    out.beside = around
    add_children(out, made, children_of(out, widgets))
    return made

fun<G, Language L, V, C, P, Int Percent, K> emit(Emitter<G, L> out, Scaled<Percent, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    if Percent <= 0:
        error_at(out.scene_location, "Scaled takes more than 0 percent"s)
    let made = widget_class(out, "Scaled", "scaled")
    add_field(out, made, "percent", to_string(Percent))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, View S, K> emit(Emitter<G, L> out, Viewport<S, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    if S.width <= 0 or S.height <= 0:
        error_at(out.scene_location, "a Viewport needs a width and a height, as in View{width: 600, height: 400}"s)
    if S.max_zoom < 0 or S.start_zoom < 0:
        error_at(out.scene_location, "the zoom of a Viewport cannot be negative"s)
    let made = widget_class(out, "Viewport", "viewport")
    add_size(out, made, S.width, S.height)
    if S.max_zoom != 0:
        add_field(out, made, "most", to_string(S.max_zoom))
    if S.start_zoom != 0:
        add_field(out, made, "start", to_string(S.start_zoom))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, K, Handlers...> emit(Emitter<G, L> out, WithEvents<K, Handlers...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    return emit_inside(out, widget.child, value, cursor)

# ---- what a function returns, and what one player sees

# Whether F takes the whole game instead of the shown value.
fun<G, Language L, V, Function F> asks_game(Emitter<G, L> out, V value, Call<F> asked) -> Bool:
    if asks_about(F, V):
        return false
    if !asks_about(F, G):
        let message = s(function_name(F)) + " must take only "s + s(type_name(G))
        if !(value is G):
            message.append(" or "s + s(type_name(V)))
        error_at(out.scene_location, message)
    return true

# Adds the function that a widget calls, F, and what it takes.
fun<G, Language L, V, Function F> add_function(Emitter<G, L> out, Emitted made, V value, Call<F> asked):
    add_field(out, made, "function", called(out, function_name(F), function_is_member(F)))
    if asks_game(out, value, asked):
        add_field(out, made, "whole_game", bool_code(out, true))
    if asks_viewer(F):
        add_field(out, made, "asks_viewer", bool_code(out, true))

# Adds the widgets of one that shows the first or the second.
fun<G, Language L, K, V, C, P> add_one_or_other(Emitter<G, L> out, Emitted made, K widget, V value, Cursor<C, P> cursor):
    let children = widgets_in(out, widget, value, cursor)
    if children.size() > 2:
        error_at(out.scene_location, short_name(out, type_name(K)) + " takes one kind and the one to show otherwise, received "s + to_string(children.size()) + " kinds"s)
    add_children(out, made, children)

fun<G, Language L, V, C, P, Function F, K, Otherwise...> emit(Emitter<G, L> out, When<F, K, Otherwise...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    if !returns_bool(F):
        error_at(out.scene_location, s(function_name(F)) + " must return Bool"s)
    let made = widget_class(out, "When", "when")
    let asked : Call<F>
    add_function(out, made, value, asked)
    add_one_or_other(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, Kinds...> emit(Emitter<G, L> out, Switch<Kinds...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Switch", "switch")
    let children = widgets_in(out, widget, value, cursor)
    let range = value_range(value)
    if !range.bounded:
        error_at(out.scene_location, "Switch needs a BInt or an enum to choose a widget, not "s + s(type_name(V)))
    if children.size() != range.high - range.low:
        let widgets = " widgets"s
        if children.size() == 1:
            widgets = " widget"s
        error_at(out.scene_location, "this Switch has "s + to_string(children.size()) + widgets + ", but "s + s(type_name(V)) + " has "s + to_string(range.high - range.low) + " values"s)
    add_children(out, made, children)
    if range.low != 0:
        add_field(out, made, "first", to_string(range.low))
    return made

# One widget for each type, in order. Each gets the value that is held, and is
# found by its type, since the place is that of the whole variable.
fun<G, Language L, V, C, P> emit(Emitter<G, L> out, CurrentValue widget, V value, Cursor<C, P> cursor) -> Emitted:
    if !is_alternative(V):
        error_at(out.scene_location, "CurrentValue needs a variable of several types, not "s + s(type_name(V)))
    let options : held_types(V)
    let widgets : Vector<Emitted>
    for option of options:
        widgets.append(emit_held(out, option, cursor))
    let made = widget_class(out, "CurrentValue", "current")
    add_children(out, made, children_of(out, widgets))
    return made

fun<G, Language L, T, C, P> emit_held(Emitter<G, L> out, T option, Cursor<C, P> cursor) -> Emitted:
    let held : Cursor<Path<T>, P>
    if cursor.code.size() != 0:
        held.code = "current_value("s + cursor.code + ")"s
    return emit_value(out, option, held)

fun<G, Language L, V, C, P, K, Otherwise...> emit(Emitter<G, L> out, OwnerOnly<K, Otherwise...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let owner : V.owner
    if !has_field(value, owner):
        error_at(out.scene_location, s(type_name(V)) + " has no field named owner"s)
    let made = widget_class(out, "OwnerOnly", "owned")
    add_one_or_other(out, made, widget, value, cursor)
    return made

# Adds the widget of what F returns, which the language reads with `code`.
fun<G, Language L, Function F, K, C, P> add_result(Emitter<G, L> out, Emitted made, K widget, Call<F> asked, String code, Cursor<C, P> cursor):
    let result : function_result(F)
    let detached : Cursor<Path<function_result(F)>, P>
    detached.code = code
    let widgets : Vector<Emitted>
    widgets.append(emit_widget(out, widget, result, detached))
    add_children(out, made, children_of(out, widgets))

fun<G, Language L, V, C, P, Function F, K> emit(Emitter<G, L> out, Computed<F, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Computed", "computed")
    let asked : Call<F>
    add_function(out, made, value, asked)
    let arguments : Vector<String>
    if asks_game(out, value, asked):
        arguments.append(root_code(out))
    else:
        arguments.append(cursor.code)
    if asks_viewer(F):
        arguments.append("state.viewer"s)
    let code = ""s
    if arguments.get(0).size() != 0:
        code = helper_call(out, "ask", called(out, function_name(F), function_is_member(F)), arguments)
    add_result(out, made, widget.child, asked, code, cursor)
    return made

fun<G, Language L, V, C, P, Function F, K, Args...> emit(Emitter<G, L> out, ComputedFor<F, K, Args...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    out.event_location = out.scene_location
    let arguments : Vector<String>
    for name, given of widget:
        if given is UIValue:
            arguments.append(given_code(out, given).code)
    let asked : Call<F>
    arguments = with_viewer(out, asked, arguments, "what is shown", true)
    let made = widget_class(out, "ComputedFor", "computed")
    let code = result_code(out, function_name(F), function_is_member(F), arguments)
    add_result(out, made, widget.child, asked, code, cursor)
    add_method(out, made, "result", "state", code)
    return made

fun<G, Language L, V, C, P, Function F, Circle Drawn, K> emit(Emitter<G, L> out, Disc<F, Drawn, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    if !returns_int(F):
        error_at(out.scene_location, s(function_name(F)) + " must return Int, the radius of a Disc"s)
    if Drawn.radius != 0:
        error_at(out.scene_location, "the radius of a Disc is what "s + s(function_name(F)) + " returns, leave it out of the Circle"s)
    let made = widget_class(out, "Disc", "disc")
    add_field(out, made, "width", to_string(Drawn.width))
    add_field(out, made, "color", color_code(out, Drawn.color))
    let asked : Call<F>
    add_function(out, made, value, asked)
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, Function F, K> emit(Emitter<G, L> out, Tinted<F, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let color : function_result(F)
    if !(color is Rgb) and !(color is Palette):
        error_at(out.scene_location, s(function_name(F)) + " must return Rgb or Palette, the color of a Tinted"s)
    let made = widget_class(out, "Tinted", "tinted")
    let asked : Call<F>
    add_function(out, made, value, asked)
    if color is Palette:
        add_field(out, made, "names", texts_code(out, enum_names(color)))
    add_widgets_in(out, made, widget, value, cursor)
    return made

fun<G, Language L, V, C, P, Function F, Stroke S> emit(Emitter<G, L> out, Polygon<F, S> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let corner : scene_element(function_result(F))
    if !is_pixel(corner):
        error_at(out.scene_location, s(function_name(F)) + " must return the corners of a Polygon, of a class with Int fields x and y"s)
    let made = widget_class(out, "Polygon", "polygon")
    add_field(out, made, "width", to_string(S.width))
    add_field(out, made, "color", color_code(out, S.color))
    let asked : Call<F>
    add_function(out, made, value, asked)
    add_widgets_in(out, made, widget, value, cursor)
    return made

# ---- fields

# A field is not a widget: its parent passes the field to the widget of
# the field.
fun<G, Language L, V, C, P, Q, Kinds...> emit(Emitter<G, L> out, Field<Q, Kinds...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let selector : Q
    let wanted = field_of(value, selector, out.scene_location)
    let made : Emitted
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    for name, field, path, relative of value, paths, local:
        if relative is Q:
            made = emit_element(out, widget, field, at_field(out, cursor, path, name))
    made.child.access = joined(out, member_name(out, wanted), made.child.access)
    made.child.attribute = s(wanted)
    return made

# Each field but the frame's resume index after its name, in a column.
fun<G, Language L, V, C, P, Kinds...> emit(Emitter<G, L> out, Fields<Kinds...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let paths : paths_type(C)
    let rows : Vector<Emitted>
    let local : paths_type(Path<V>)
    for name, field, path, relative of value, paths, local:
        if !(relative is V.resume_index):
            rows.append(titled_field(out, field, s(name), at_field(out, cursor, path, name)))
    let made = widget_class(out, "Column", "fields")
    add_children(out, made, children_of(out, rows))
    return made

# Each field in a column. A field that is alone needs no column: its parent
# passes the field to its widget, as for `Field`.
fun<G, Language L, V, C, P> emit(Emitter<G, L> out, Unnamed widget, V value, Cursor<C, P> cursor) -> Emitted:
    let paths : paths_type(C)
    let rows : Vector<Emitted>
    let local : paths_type(Path<V>)
    for name, field, path, relative of value, paths, local:
        if !(relative is V.resume_index):
            let row = emit_value(out, field, at_field(out, cursor, path, name))
            row.child.access = joined(out, member_name(out, name), row.child.access)
            row.child.attribute = s(name)
            rows.append(row)
    if rows.size() == 1:
        return rows.get(0)
    let made = widget_class(out, "Column", "unnamed")
    add_children(out, made, children_of(out, rows))
    return made

fun<A, B> same_field(A relative, B selector) -> Bool:
    return relative is B

# The selected fields, in the order of the paths.
fun<G, Language L, V, C, P, Paths...> emit(Emitter<G, L> out, NamedFields<Paths...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let paths : paths_type(C)
    let rows : Vector<Emitted>
    let local : paths_type(Path<V>)
    for selector of widget:
        field_of(value, selector, out.scene_location)
        for name, field, path, relative of value, paths, local:
            if same_field(relative, selector):
                rows.append(titled_field(out, field, s(name), at_field(out, cursor, path, name)))
    let made = widget_class(out, "Column", "fields")
    add_children(out, made, children_of(out, rows))
    return made

fun<G, Language L, F, C, P> titled_field(Emitter<G, L> out, F field, String name, Cursor<C, P> cursor) -> Emitted:
    let child = emit_value(out, field, cursor).child
    child.access = joined(out, member_name(out, name), child.access)
    if untitled_scalar(type F, type C):
        let plain : Emitted
        plain.child = child
        plain.child.attribute = name
        return plain
    let row = titled_class(out, name + ": "s, child)
    row = declare(out, row, path_name(out, cursor.path) + "Titled"s, path_text(cursor.path) + ": Titled"s)
    row.child.attribute = name
    return row

# ---- collections

# Writes the class of a part of a value, with the widget given in `widget` if
# there is one, otherwise with that of its type.
fun<G, Language L, K, T, C, P> emit_element(Emitter<G, L> out, K widget, T element, Cursor<C, P> cursor) -> Emitted:
    let made : Emitted
    let given = false
    for name, child of widget:
        if child is Drawable:
            if given:
                error_at(out.scene_location, "only one element widget can be given")
            made = emit_shown(out, child, element, cursor)
            given = true
    if !given:
        made = emit_value(out, element, cursor)
    return made

# Writes the class of the elements of a collection, which the language reads
# with `code`.
fun<G, Language L, K, T, C, P> item_of(Emitter<G, L> out, K widget, T element, String code, Cursor<C, P> cursor) -> Child:
    out.elements.append(code)
    out.element_fields.append(number_fields(element))
    let indexed : Cursor<indexed_path(C), P>
    indexed.code = code
    let item = emit_element(out, widget, element, indexed).child
    out.elements.drop_back(1)
    out.element_fields.drop_back(1)
    item.attribute = "item"s
    return item

# As `item_of`, for the elements of a list, a vector or an array.
fun<G, Language L, K, T, C, P> list_item(Emitter<G, L> out, K widget, T element, Cursor<C, P> cursor) -> Child:
    let code = vector_element(out, cursor.code, index_code(out, out.elements.size()))
    return item_of(out, widget, element, code, cursor)

fun<G, Language L, C, P, Int Columns, T, Int N, Kinds...> emit(Emitter<G, L> out, Grid<Columns, Kinds...> widget, T[N] value, Cursor<C, P> cursor) -> Emitted:
    let element : T
    let item = item_of(out, widget, element, array_element(out, cursor.code, index_code(out, out.elements.size())), cursor)
    let made = widget_class(out, "Grid", "grid")
    add_field(out, made, "columns", to_string(Columns))
    add_field(out, made, "count", to_string(N))
    add_field(out, made, "item", child_code(out, item))
    return made

fun<G, Language L, C, P, T, Int Columns, Int Rows> emit(Emitter<G, L> out, Grid2D widget, T[Columns][Rows] value, Cursor<C, P> cursor) -> Emitted:
    return emit(out, matrix_layout(value), value, cursor)

fun<G, Language L, V, C, P, Kinds...> emit(Emitter<G, L> out, List<Kinds...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let element : scene_element(V)
    let item = list_item(out, widget, element, cursor)
    let made = widget_class(out, "List", "list")
    add_field(out, made, "item", child_code(out, item))
    return made

fun<G, Language L, V, C, P, X, Y, Kinds...> emit(Emitter<G, L> out, Scatter<X, Y, Kinds...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let element : scene_element(V)
    let x : X
    let y : Y
    let item = list_item(out, widget, element, cursor)
    let made = widget_class(out, "Scatter", "scatter")
    add_field(out, made, "x", quoted(out, member_name(out, field_of(element, x, out.scene_location))))
    add_field(out, made, "y", quoted(out, member_name(out, field_of(element, y, out.scene_location))))
    add_field(out, made, "item", child_code(out, item))
    return made

# ---- elements at the pixels that functions of the game give

# Returns the arguments of a function, with the viewer after them when it takes
# one more. F returns `result`.
fun<G, Language L, Function F> with_viewer(Emitter<G, L> out, Call<F> asked, Vector<String> arguments, StringLiteral result, Bool valid) -> Vector<String>:
    let given = arguments
    let arity = arity_after_game(F, G)
    if arity == arguments.size() + 1:
        given.append("state.viewer"s)
    else if arity != arguments.size():
        valid = false
    if !valid:
        signature_error(out, out.scene_location, function_name(F), type_name(G), result, arguments.size())
    return given

# The pixel that X and Y give from the game and the arguments.
fun<G, Language L, Function X, Function Y> pixel_code(Emitter<G, L> out, Call<X> x, Call<Y> y, Vector<String> arguments) -> String:
    let across = call_code(out, function_name(X), function_is_member(X), with_viewer(out, x, arguments, "Int", returns_int(X)))
    let down = call_code(out, function_name(Y), function_is_member(Y), with_viewer(out, y, arguments, "Int", returns_int(Y)))
    if is_python(out):
        return across + ", "s + down
    return "["s + across + ", "s + down + "]"s

# The pixel that F gives from the game and the arguments.
fun<G, Language L, Function F> pixel_code(Emitter<G, L> out, Call<F> position, Vector<String> arguments) -> String:
    let pixel : function_result(F)
    return helper_call(out, "pixel", called(out, function_name(F), function_is_member(F)), with_viewer(out, position, arguments, "a class with Int fields x and y", is_pixel(pixel)))

# What the functions of a Placed take after the game: the index of the
# element, after those of the enclosing collections in an EveryIndex.
fun<G, Language L> element_arguments(Emitter<G, L> out) -> Vector<String>:
    let arguments : Vector<String>
    if out.every_index:
        let i = 0
        while i < out.elements.size():
            arguments.append(index_code(out, i))
            i = i + 1
    # not for what is inside of the elements
    out.every_index = false
    arguments.append("i"s)
    return arguments

fun<G, Language L, K, V, C, P> placed_class(Emitter<G, L> out, K widget, V value, String pixel, Cursor<C, P> cursor) -> Emitted:
    let element : scene_element(V)
    let item = list_item(out, widget, element, cursor)
    let made = widget_class(out, "Placed", "placed")
    add_field(out, made, "item", child_code(out, item))
    add_method(out, made, "position", "state, i", pixel)
    return made

fun<G, Language L, V, C, P, Function X, Function Y, Kinds...> emit(Emitter<G, L> out, Placed<X, Y, Kinds...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let x : Call<X>
    let y : Call<Y>
    return placed_class(out, widget, value, pixel_code(out, x, y, element_arguments(out)), cursor)

fun<G, Language L, V, C, P, Function F, Kinds...> emit(Emitter<G, L> out, PlacedAt<F, Kinds...> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let where : Call<F>
    return placed_class(out, widget, value, pixel_code(out, where, element_arguments(out)), cursor)

fun<G, Language L, V, C, P, K> emit(Emitter<G, L> out, Stacked<K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = emit_inside(out, widget.child, value, cursor)
    add_text(out, made, field_text(out, "stack", bool_code(out, true)))
    return made

fun<G, Language L, V, C, P, K> emit(Emitter<G, L> out, Centered<K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    let made = emit_inside(out, widget.child, value, cursor)
    add_text(out, made, field_text(out, "middle", bool_code(out, true)))
    return made

fun<G, Language L, V, C, P, Int Milliseconds, K> emit(Emitter<G, L> out, Glides<Milliseconds, K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    if Milliseconds <= 0:
        error_at(out.scene_location, "Glides takes more than 0 milliseconds"s)
    let made = emit_inside(out, widget.child, value, cursor)
    add_text(out, made, field_text(out, "glides", to_string(Milliseconds)))
    return made

fun<G, Language L, V, C, P, K> emit(Emitter<G, L> out, EveryIndex<K> widget, V value, Cursor<C, P> cursor) -> Emitted:
    out.every_index = true
    return emit_inside(out, widget.child, value, cursor)
