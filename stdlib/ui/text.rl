# A text snapshot of a game, using the same to_scene rules as the windows.
# Pass the viewer's seat, -1 for public information or -2 for all players.
import ui.scene
import ui.access

# A widget that can write its value at the simulation path C.
trait<V, K> TextWidget:
    fun<G, C> write_widget(G game, TextView viewer, K widget, V value, C path) -> String

fun<G, K, V, C> text_widget(G game, TextView viewer, K widget, V value, C path) -> String:
    if viewer.handled:
        return ""s
    if widget is TextWidget<V>:
        return write_widget(game, viewer, widget, value, path)
    let name = s(type_name(K))
    let i = 0
    while i < name.size() and !name.substring_matches("<", i):
        i = i + 1
    name.drop_back(name.size() - i)
    return "<"s + name + ">"s

fun<G, V, C> text_at(G game, TextView viewer, V value, C path) -> String:
    let widget : to_scene(C)
    return text_widget(game, viewer, widget, value, path)

# Render the current state without advancing the game.
fun<G> render_text(G game, Int viewer) -> String:
    let root : Path<G>
    let view : TextView
    view.seat = viewer
    return text_at(game, view, game, root)

fun<G> render_text(G game) -> String:
    return render_text(game, -1)

fun<G, V, C, Text T> write_widget(G game, TextView viewer, Label<T> widget, V value, C path) -> String:
    let text = s(T.prefix)
    if value is String:
        text.append(value)
    else if is_bounded_number(value):
        text.append(to_string(number_in(value)))
    else if value is StringSerializable:
        text.append(to_string(value))
    else:
        text.append(type_name(V))
    text.append(T.suffix)
    return text

fun<G, V, C, Style S> write_widget(G game, TextView viewer, Square<S> widget, V value, C path) -> String:
    if s(S.text) == "":
        if viewer.describe:
            let color = S.color
            if color is Rgb:
                return "X"s
        return "."s
    return s(S.text)

fun<G, V, C, StringLiteral Title> write_widget(G game, TextView viewer, Caption<Title> widget, V value, C path) -> String:
    return s(Title)

fun<G, V, C> write_widget(G game, TextView viewer, Unseen widget, V value, C path) -> String:
    return ""s

fun<G, V, C> write_widget(G game, TextView viewer, EnumLabel widget, V value, C path) -> String:
    if value is Enum:
        return s(as_string_literal(value))
    return ""s

fun<G, V, C, StringLiteral Title, H...> write_widget(G game, TextView viewer, Button<Title, H...> widget, V value, C path) -> String:
    if viewer.describe:
        let label = text_handlers(game, viewer, widget)
        if label.size() == 0:
            return s(Title) + " (disabled)"s
        return s(Title) + " "s + label
    return "["s + s(Title) + "]"s

fun append_part(String out, String part, StringLiteral separator):
    if part.size() != 0:
        if out.size() != 0:
            out.append(separator)
        out.append(part)

fun<G, V, C, K> text_children(G game, TextView viewer, K widget, V value, C path, StringLiteral separator) -> String:
    let out : String
    for child of widget:
        if child is Drawable:
            append_part(out, text_widget(game, viewer, child, value, path), separator)
    return out

fun<G, V, C, K...> write_widget(G game, TextView viewer, Column<K...> widget, V value, C path) -> String:
    return text_children(game, viewer, widget, value, path, "\n")

fun<G, V, C, K...> write_widget(G game, TextView viewer, Row<K...> widget, V value, C path) -> String:
    if viewer.describe:
        return text_children(game, viewer, widget, value, path, "\n")
    return text_children(game, viewer, widget, value, path, "  ")

# Use the child supplied by the widget, falling back to the rule at this path.
fun<G, V, C, K> text_element(G game, TextView viewer, K widget, V value, C path) -> String:
    for child of widget:
        if child is Drawable:
            return text_widget(game, viewer, child, value, path)
    return text_at(game, viewer, value, path)

fun<G, V, C, Q, K...> write_widget(G game, TextView viewer, Field<Q, K...> widget, V value, C path) -> String:
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    for name, field, full, relative of value, paths, local:
        if relative is Q:
            return text_element(game, viewer, widget, field, full)
    error_at(source_location(to_scene(C)), "invalid field "s + s(type_name(Q)))
    return ""s

fun<G, V, C, K...> write_widget(G game, TextView viewer, Fields<K...> widget, V value, C path) -> String:
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    let out : String
    for name, field, full, relative of value, paths, local:
        if !(relative is V.resume_index):
            let content = text_at(game, viewer, field, full)
            if content.size() != 0:
                append_part(out, s(name) + ": "s + content, "\n")
    return out

fun<G, V, C, Int N, Int Columns, K...> write_widget(G game, TextView viewer, Grid<Columns, K...> widget, V[N] value, C path) -> String:
    let item : indexed_path(C)
    let out : String
    let i = 0
    if Columns <= 0:
        error_at(source_location(to_scene(C)), "Grid needs a positive column count"s)
        return ""s
    while i < N and !viewer.handled:
        if i > 0:
            if i % Columns == 0:
                out.append("\n")
            else:
                out.append(" ")
        out.append(text_item(game, viewer, widget, value[i], item, i, Columns))
        i = i + 1
    return out

fun<G, V, C, Int N, Int M> write_widget(G game, TextView viewer, Grid2D widget, V[N][M] value, C path) -> String:
    if !viewer.describe:
        return write_widget(game, viewer, matrix_layout(value), value, path)
    let item : indexed_path(indexed_path(C))
    let out = "Grid "s + to_string(N) + "x"s + to_string(M)
    let controls : String
    out.append("\n     ")
    let column = 0
    while column < N:
        out.append(to_string(column % 10))
        column = column + 1
    let y = 0
    while y < M and !viewer.handled:
        viewer.indices.append(y)
        let x = 0
        out.append("\n")
        if y < 10:
            out.append(" ")
        out.append(to_string(y) + " | "s)
        while x < N and !viewer.handled:
            viewer.indices.append(x)
            let label = text_at(game, viewer, value[y][x], item)
            out.append(label)
            if label.size() != 0 and !viewer.handled:
                let events = path_events(game, viewer, item)
                if events.size() != 0:
                    controls.append("\n"s + position(x, y) + " "s + events)
            viewer.indices.pop()
            x = x + 1
        viewer.indices.pop()
        y = y + 1
    return out + controls

fun<G, V, C, K...> write_widget(G game, TextView viewer, Switch<K...> widget, V value, C path) -> String:
    let chosen = 0
    if value is Bool:
        chosen = int(value)
    else if value is Enum:
        chosen = as_int(value)
    else:
        chosen = number_in(value) - value_range(value).low
    for child of widget:
        if chosen == 0:
            return text_widget(game, viewer, child, value, path)
        chosen = chosen - 1
    return "?"s

fun<G, V, C, Paths...> write_widget(G game, TextView viewer, NamedFields<Paths...> widget, V value, C path) -> String:
    let out : String
    for selector of widget:
        using Q = type(selector)
        let field : Field<Q>
        let content = text_widget(game, viewer, field, value, path)
        if content.size() != 0:
            append_part(out, s(field_step(selector, source_location(to_scene(C)))) + ": "s + content, "\n")
    return out

fun<G, V, C, K...> write_widget(G game, TextView viewer, List<K...> widget, Vector<V> value, C path) -> String:
    let item : indexed_path(C)
    let out : String
    let i = 0
    while i < value.size() and !viewer.handled:
        append_part(out, text_item(game, viewer, widget, value.get(i), item, i, 0), ", ")
        i = i + 1
    return "["s + out + "]"s

fun<G, V, Int N, C, K...> write_widget(G game, TextView viewer, List<K...> widget, BoundedVector<V, N> value, C path) -> String:
    let item : indexed_path(C)
    let out : String
    let i = 0
    while i < value.size() and !viewer.handled:
        append_part(out, text_item(game, viewer, widget, value.get(i), item, i, 0), ", ")
        i = i + 1
    return "["s + out + "]"s

fun<G, V, C, StringLiteral Title, K> write_widget(G game, TextView viewer, Titled<Title, K> widget, V value, C path) -> String:
    return s(Title) + text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K...> write_widget(G game, TextView viewer, Layers<K...> widget, V value, C path) -> String:
    return text_children(game, viewer, widget, value, path, "\n")

fun<G, V, C, Int W, K...> write_widget(G game, TextView viewer, Wrap<W, K...> widget, V value, C path) -> String:
    if viewer.describe:
        return text_children(game, viewer, widget, value, path, "\n")
    return text_children(game, viewer, widget, value, path, "  ")

fun<G, V, C, K> text_branch(G game, TextView viewer, K widget, V value, C path, Bool first) -> String:
    let show = first
    for child of widget:
        if show:
            return text_widget(game, viewer, child, value, path)
        show = true
    return ""s

fun<G, V, C, K, Rest...> write_widget(G game, TextView viewer, OwnerOnly<K, Rest...> widget, V value, C path) -> String:
    let paths : paths_type(Path<V>)
    for name, field, relative of value, paths:
        if relative is V.owner:
            let owner = number_in(field)
            if field is Int:
                owner = field
            return text_branch(game, viewer, widget, value, path, owner == -1 or viewer.seat == -2 or viewer.seat == owner)
    return ""s

# A computed value has its own paths. A condition keeps the original path.
fun<G, V, C, R, Function F> text_query(G game, TextView viewer, R out, V value, C path, Call<F> query) -> Bool:
    if asks_about(F, V):
        if asks_viewer(F):
            if can F(value, viewer.seat):
                out = F(value, viewer.seat)
                return true
        else if can F(value):
            out = F(value)
            return true
    else if asks_about(F, G):
        if asks_viewer(F):
            if can F(game, viewer.seat):
                out = F(game, viewer.seat)
                return true
        else if can F(game):
            out = F(game)
            return true
    else:
        error_at(source_location(to_scene(C)), s(function_name(F)) + " cannot be called on this value or game"s)
    return false

fun<G, V, C, Function F, K> write_widget(G game, TextView viewer, Computed<F, K> widget, V value, C path) -> String:
    let query : Call<F>
    let result : function_result(F)
    if text_query(game, viewer, result, value, path, query):
        let root : Path<function_result(F)>
        return text_widget(game, viewer, widget.child, result, root)
    return ""s

fun<G, V, C, Function F, K, Rest...> write_widget(G game, TextView viewer, When<F, K, Rest...> widget, V value, C path) -> String:
    let query : Call<F>
    let result = false
    if text_query(game, viewer, result, value, path, query):
        return text_branch(game, viewer, widget, value, path, result)
    return ""s

fun<G, V, C, K> write_widget(G game, TextView viewer, Framed<K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K> write_widget(G game, TextView viewer, Centered<K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, Sizes S, K> write_widget(G game, TextView viewer, WithSizes<S, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, Area A, K> write_widget(G game, TextView viewer, Boxed<A, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K> write_widget(G game, TextView viewer, Unmarked<K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K> write_widget(G game, TextView viewer, InputBlocking<K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K, Tip> write_widget(G game, TextView viewer, WithTooltip<K, Tip> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K, H...> write_widget(G game, TextView viewer, WithEvents<K, H...> widget, V value, C path) -> String:
    let label = text_widget(game, viewer, widget.child, value, path)
    if viewer.describe and !viewer.handled and label.size() != 0:
        append_part(label, text_handlers(game, viewer, widget), " ")
    return label

fun<G, V, C, Int P, K> write_widget(G game, TextView viewer, Scaled<P, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, View S, K> write_widget(G game, TextView viewer, Viewport<S, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, Buttons B, K> write_widget(G game, TextView viewer, WithButtons<B, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, Function F, K> write_widget(G game, TextView viewer, Tinted<F, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, Int M, K> write_widget(G game, TextView viewer, Glides<M, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, Int N, C, K...> write_widget(G game, TextView viewer, List<K...> widget, V[N] value, C path) -> String:
    let item : indexed_path(C)
    let out : String
    let i = 0
    while i < N and !viewer.handled:
        append_part(out, text_item(game, viewer, widget, value[i], item, i, 0), ", ")
        i = i + 1
    return "["s + out + "]"s

fun<G, V, C, StringLiteral File, Int W, Int H> write_widget(G game, TextView viewer, Picture<File, W, H> widget, V value, C path) -> String:
    return "<"s + s(File) + ">"s

fun position(Int x, Int y) -> String:
    return "("s + to_string(x) + ","s + to_string(y) + ")"s

fun<G> walk_ui(G game, TextView view, Int target) -> String:
    view.describe = true
    view.count = 0
    view.target = target
    view.handled = false
    let root : Path<G>
    return text_at(game, view, game, root)

# Describe visible widgets and their enabled interactions in traversal order.
fun<G> describe_ui(G game, TextView view) -> String:
    return walk_ui(game, view, -1)

# Repeat the traversal and invoke the interaction with this snapshot-local ID.
fun<G> click_ui(G game, TextView view, Int id) -> Bool:
    if id < 0:
        return false
    walk_ui(game, view, id)
    return view.handled

fun<G, V, C, A...> write_widget(G game, TextView view, ActionButtons<A...> widget, V value, C path) -> String:
    if !view.describe:
        return "<ActionButtons>"s
    return text_buttons(game, view, widget)

fun<G, V, C, A...> write_widget(G game, TextView view, LegalButtons<A...> widget, V value, C path) -> String:
    if !view.describe:
        return "<LegalButtons>"s
    return text_buttons(game, view, widget)

fun<V, Q> text_coordinate(V value, Q selector) -> Int:
    let paths : paths_type(Path<V>)
    for name, field, relative of value, paths:
        if relative is Q:
            if field is Int:
                return field
            else:
                return number_in(field)
    return 0

fun<G, V, C, X, Y, K...> text_point(G game, TextView view, Scatter<X, Y, K...> widget, V value, C path, Int index) -> String:
    let x : X
    let y : Y
    view.indices.append(index)
    let label = text_element(game, view, widget, value, path)
    let out : String
    if label.size() != 0 and !view.handled:
        out = s(type_name(V)) + " "s + to_string(index) + " "s + label + " "s + position(text_coordinate(value, x), text_coordinate(value, y))
        let events = path_events(game, view, path)
        if events.size() != 0:
            out.append(" "s + events)
    view.indices.pop()
    return out

fun<G, V, Int N, C, X, Y, K...> write_widget(G game, TextView view, Scatter<X, Y, K...> widget, BoundedVector<V, N> value, C path) -> String:
    if !view.describe:
        return "<Scatter>"s
    let item : indexed_path(C)
    let out : String
    let i = 0
    while i < value.size() and !view.handled:
        append_part(out, text_point(game, view, widget, value.get(i), item, i), "\n")
        i = i + 1
    return out

fun<G, V, C, X, Y, K...> write_widget(G game, TextView view, Scatter<X, Y, K...> widget, Vector<V> value, C path) -> String:
    if !view.describe:
        return "<Scatter>"s
    let item : indexed_path(C)
    let out : String
    let i = 0
    while i < value.size() and !view.handled:
        append_part(out, text_point(game, view, widget, value.get(i), item, i), "\n")
        i = i + 1
    return out


fun<G, V, K, C> text_item(G game, TextView view, K widget, V value, C path, Int index, Int columns) -> String:
    if !view.describe:
        return text_element(game, view, widget, value, path)
    view.indices.append(index)
    let label = text_element(game, view, widget, value, path)
    if label.size() != 0 and !view.handled:
        if columns > 0:
            label = position(index % columns, index / columns) + " "s + label
        else:
            label = "item "s + to_string(index) + " "s + label
        append_part(label, path_events(game, view, path), " ")
    view.indices.pop()
    return label
