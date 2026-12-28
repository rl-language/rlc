# A text snapshot of a game, using the same to_scene rules as the windows.
# Pass the viewer's seat, -1 for public information or -2 for all players.
import ui.scene
import ui.signatures

# A widget that can write its value at the simulation path C.
trait<V, K> TextWidget:
    fun<G, C> write_widget(G game, Int viewer, K widget, V value, C path) -> String

fun<G, K, V, C> text_widget(G game, Int viewer, K widget, V value, C path) -> String:
    if widget is TextWidget<V>:
        return write_widget(game, viewer, widget, value, path)
    let name = s(type_name(K))
    let i = 0
    while i < name.size() and !name.substring_matches("<", i):
        i = i + 1
    name.drop_back(name.size() - i)
    return "<"s + name + ">"s

fun<G, V, C> text_at(G game, Int viewer, V value, C path) -> String:
    let widget : to_scene(C)
    return text_widget(game, viewer, widget, value, path)

# Render the current state without advancing the game.
fun<G> render_text(G game, Int viewer) -> String:
    let root : Path<G>
    return text_at(game, viewer, game, root)

fun<G> render_text(G game) -> String:
    return render_text(game, -1)

fun<G, V, C, Text T> write_widget(G game, Int viewer, Label<T> widget, V value, C path) -> String:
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

fun<G, V, C, Style S> write_widget(G game, Int viewer, Square<S> widget, V value, C path) -> String:
    if s(S.text) == "":
        return "."s
    return s(S.text)

fun<G, V, C, StringLiteral Title> write_widget(G game, Int viewer, Caption<Title> widget, V value, C path) -> String:
    return s(Title)

fun<G, V, C> write_widget(G game, Int viewer, Unseen widget, V value, C path) -> String:
    return ""s

fun<G, V, C> write_widget(G game, Int viewer, EnumLabel widget, V value, C path) -> String:
    if value is Enum:
        return s(as_string_literal(value))
    return ""s

fun<G, V, C, StringLiteral Title, H...> write_widget(G game, Int viewer, Button<Title, H...> widget, V value, C path) -> String:
    return "["s + s(Title) + "]"s

fun append_part(String out, String part, StringLiteral separator):
    if part.size() != 0:
        if out.size() != 0:
            out.append(separator)
        out.append(part)

fun<G, V, C, K> text_children(G game, Int viewer, K widget, V value, C path, StringLiteral separator) -> String:
    let out : String
    for child of widget:
        if child is Drawable:
            append_part(out, text_widget(game, viewer, child, value, path), separator)
    return out

fun<G, V, C, K...> write_widget(G game, Int viewer, Column<K...> widget, V value, C path) -> String:
    return text_children(game, viewer, widget, value, path, "\n")

fun<G, V, C, K...> write_widget(G game, Int viewer, Row<K...> widget, V value, C path) -> String:
    return text_children(game, viewer, widget, value, path, "  ")

# Use the child supplied by the widget, falling back to the rule at this path.
fun<G, V, C, K> text_element(G game, Int viewer, K widget, V value, C path) -> String:
    for child of widget:
        if child is Drawable:
            return text_widget(game, viewer, child, value, path)
    return text_at(game, viewer, value, path)

fun<G, V, C, Q, K...> write_widget(G game, Int viewer, Field<Q, K...> widget, V value, C path) -> String:
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    for name, field, full, relative of value, paths, local:
        if relative is Q:
            return text_element(game, viewer, widget, field, full)
    error_at(source_location(to_scene(C)), "invalid field "s + s(type_name(Q)))
    return ""s

fun<G, V, C, K...> write_widget(G game, Int viewer, Fields<K...> widget, V value, C path) -> String:
    let paths : paths_type(C)
    let local : paths_type(Path<V>)
    let out : String
    for name, field, full, relative of value, paths, local:
        if !(relative is V.resume_index):
            let content = text_at(game, viewer, field, full)
            if content.size() != 0:
                append_part(out, s(name) + ": "s + content, "\n")
    return out

fun<G, V, C, Int N, Int Columns, K...> write_widget(G game, Int viewer, Grid<Columns, K...> widget, V[N] value, C path) -> String:
    let item : indexed_path(C)
    let out : String
    let i = 0
    if Columns <= 0:
        error_at(source_location(to_scene(C)), "Grid needs a positive column count"s)
        return ""s
    while i < N:
        if i > 0:
            if i % Columns == 0:
                out.append("\n")
            else:
                out.append(" ")
        out.append(text_element(game, viewer, widget, value[i], item))
        i = i + 1
    return out

fun<G, V, C, Int N, Int M> write_widget(G game, Int viewer, Grid2D widget, V[N][M] value, C path) -> String:
    return write_widget(game, viewer, matrix_layout(value), value, path)

fun<G, V, C, K...> write_widget(G game, Int viewer, Switch<K...> widget, V value, C path) -> String:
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

fun<G, V, C, Paths...> write_widget(G game, Int viewer, NamedFields<Paths...> widget, V value, C path) -> String:
    let out : String
    for selector of widget:
        using Q = type(selector)
        let field : Field<Q>
        let content = text_widget(game, viewer, field, value, path)
        if content.size() != 0:
            append_part(out, s(field_step(selector, source_location(to_scene(C)))) + ": "s + content, "\n")
    return out

fun<G, V, C, K...> write_widget(G game, Int viewer, List<K...> widget, Vector<V> value, C path) -> String:
    let item : indexed_path(C)
    let out : String
    for element in value:
        append_part(out, text_element(game, viewer, widget, element, item), ", ")
    return "["s + out + "]"s

fun<G, V, Int N, C, K...> write_widget(G game, Int viewer, List<K...> widget, BoundedVector<V, N> value, C path) -> String:
    let item : indexed_path(C)
    let out : String
    for element in value:
        append_part(out, text_element(game, viewer, widget, element, item), ", ")
    return "["s + out + "]"s

fun<G, V, C, StringLiteral Title, K> write_widget(G game, Int viewer, Titled<Title, K> widget, V value, C path) -> String:
    return s(Title) + text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K...> write_widget(G game, Int viewer, Layers<K...> widget, V value, C path) -> String:
    return text_children(game, viewer, widget, value, path, "\n")

fun<G, V, C, Int W, K...> write_widget(G game, Int viewer, Wrap<W, K...> widget, V value, C path) -> String:
    return text_children(game, viewer, widget, value, path, "  ")

fun<G, V, C, K> text_branch(G game, Int viewer, K widget, V value, C path, Bool first) -> String:
    let show = first
    for child of widget:
        if show:
            return text_widget(game, viewer, child, value, path)
        show = true
    return ""s

fun<G, V, C, K, Rest...> write_widget(G game, Int viewer, OwnerOnly<K, Rest...> widget, V value, C path) -> String:
    let paths : paths_type(Path<V>)
    for name, field, relative of value, paths:
        if relative is V.owner:
            let owner = number_in(field)
            if field is Int:
                owner = field
            return text_branch(game, viewer, widget, value, path, owner == -1 or viewer == -2 or viewer == owner)
    return ""s

# A computed value has its own paths. A condition keeps the original path.
fun<G, V, C, R, Function F> text_query(G game, Int viewer, R out, V value, C path, Call<F> query) -> Bool:
    if asks_about(F, V):
        if asks_viewer(F):
            if can F(value, viewer):
                out = F(value, viewer)
                return true
        else if can F(value):
            out = F(value)
            return true
    else if asks_about(F, G):
        if asks_viewer(F):
            if can F(game, viewer):
                out = F(game, viewer)
                return true
        else if can F(game):
            out = F(game)
            return true
    else:
        error_at(source_location(to_scene(C)), s(function_name(F)) + " cannot be called on this value or game"s)
    return false

fun<G, V, C, Function F, K> write_widget(G game, Int viewer, Computed<F, K> widget, V value, C path) -> String:
    let query : Call<F>
    let result : function_result(F)
    if text_query(game, viewer, result, value, path, query):
        let root : Path<function_result(F)>
        return text_widget(game, viewer, widget.child, result, root)
    return ""s

fun<G, V, C, Function F, K, Rest...> write_widget(G game, Int viewer, When<F, K, Rest...> widget, V value, C path) -> String:
    let query : Call<F>
    let result = false
    if text_query(game, viewer, result, value, path, query):
        return text_branch(game, viewer, widget, value, path, result)
    return ""s

fun<G, V, C, K> write_widget(G game, Int viewer, Framed<K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K> write_widget(G game, Int viewer, Centered<K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, Sizes S, K> write_widget(G game, Int viewer, WithSizes<S, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, Area A, K> write_widget(G game, Int viewer, Boxed<A, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K> write_widget(G game, Int viewer, Unmarked<K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K> write_widget(G game, Int viewer, InputBlocking<K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K, Tip> write_widget(G game, Int viewer, WithTooltip<K, Tip> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, K, H...> write_widget(G game, Int viewer, WithEvents<K, H...> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, Int P, K> write_widget(G game, Int viewer, Scaled<P, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, View S, K> write_widget(G game, Int viewer, Viewport<S, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, Buttons B, K> write_widget(G game, Int viewer, WithButtons<B, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, Function F, K> write_widget(G game, Int viewer, Tinted<F, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, C, Int M, K> write_widget(G game, Int viewer, Glides<M, K> widget, V value, C path) -> String:
    return text_widget(game, viewer, widget.child, value, path)

fun<G, V, Int N, C, K...> write_widget(G game, Int viewer, List<K...> widget, V[N] value, C path) -> String:
    let item : indexed_path(C)
    let out : String
    let i = 0
    while i < N:
        append_part(out, text_element(game, viewer, widget, value[i], item), ", ")
        i = i + 1
    return "["s + out + "]"s

fun<G, V, C, StringLiteral File, Int W, Int H> write_widget(G game, Int viewer, Picture<File, W, H> widget, V value, C path) -> String:
    return "<"s + s(File) + ">"s
