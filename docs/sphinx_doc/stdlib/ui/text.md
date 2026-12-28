# ui.text

A text snapshot of a game, using the same to_scene rules as the windows.
Pass the viewer's seat, -1 for public information or -2 for all players.

```rlc
import ui.text
```

It also imports [`ui.scene`](../ui/scene.md), [`ui.access`](../ui/access.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/text.rl)

## TextWidget

```rlc
trait<V, K> TextWidget:
    fun<G, C> write_widget(G game, TextView viewer, K widget, V value, C path) -> String
```

A widget that can write its value at the simulation path C.

## Functions

```rlc
fun<G, K, V, C> text_widget(
    G game,
    TextView viewer,
    K widget,
    V value,
    C path
) -> String
fun<G, V, C> text_at(G game, TextView viewer, V value, C path) -> String
```

```rlc
fun<G> render_text(G game, Int viewer) -> String
fun<G> render_text(G game) -> String
```

Render the current state without advancing the game.

```rlc
fun<G, V, C, Text T> write_widget(
    G game,
    TextView viewer,
    Label<T> widget,
    V value,
    C path
) -> String
fun<G, V, C, Style S> write_widget(
    G game,
    TextView viewer,
    Square<S> widget,
    V value,
    C path
) -> String
fun<G, V, C, StringLiteral Title> write_widget(
    G game,
    TextView viewer,
    Caption<Title> widget,
    V value,
    C path
) -> String
fun<G, V, C> write_widget(
    G game,
    TextView viewer,
    Unseen widget,
    V value,
    C path
) -> String
fun<G, V, C> write_widget(
    G game,
    TextView viewer,
    EnumLabel widget,
    V value,
    C path
) -> String
fun<G, V, C, StringLiteral Title, H...> write_widget(
    G game,
    TextView viewer,
    Button<Title, H...> widget,
    V value,
    C path
) -> String
fun append_part(String out, String part, StringLiteral separator)
fun<G, V, C, K> text_children(
    G game,
    TextView viewer,
    K widget,
    V value,
    C path,
    StringLiteral separator
) -> String
fun<G, V, C, K...> write_widget(
    G game,
    TextView viewer,
    Column<K...> widget,
    V value,
    C path
) -> String
fun<G, V, C, K...> write_widget(
    G game,
    TextView viewer,
    Row<K...> widget,
    V value,
    C path
) -> String
```

```rlc
fun<G, V, C, K> text_element(
    G game,
    TextView viewer,
    K widget,
    V value,
    C path
) -> String
```

Use the child supplied by the widget, falling back to the rule at this path.

```rlc
fun<G, V, C, Q, K...> write_widget(
    G game,
    TextView viewer,
    Field<Q, K...> widget,
    V value,
    C path
) -> String
fun<G, V, C, K...> write_widget(
    G game,
    TextView viewer,
    Fields<K...> widget,
    V value,
    C path
) -> String
fun<G, V, C, Int N, Int Columns, K...> write_widget(
    G game,
    TextView viewer,
    Grid<Columns, K...> widget,
    V[N] value,
    C path
) -> String
fun<G, V, C, Int N, Int M> write_widget(
    G game,
    TextView viewer,
    Grid2D widget,
    V[N][M] value,
    C path
) -> String
fun<G, V, C, K...> write_widget(
    G game,
    TextView viewer,
    Switch<K...> widget,
    V value,
    C path
) -> String
fun<G, V, C, Paths...> write_widget(
    G game,
    TextView viewer,
    NamedFields<Paths...> widget,
    V value,
    C path
) -> String
fun<G, V, C, K...> write_widget(
    G game,
    TextView viewer,
    List<K...> widget,
    Vector<V> value,
    C path
) -> String
fun<G, V, Int N, C, K...> write_widget(
    G game,
    TextView viewer,
    List<K...> widget,
    BoundedVector<V, N> value,
    C path
) -> String
fun<G, V, C, StringLiteral Title, K> write_widget(
    G game,
    TextView viewer,
    Titled<Title, K> widget,
    V value,
    C path
) -> String
fun<G, V, C, K...> write_widget(
    G game,
    TextView viewer,
    Layers<K...> widget,
    V value,
    C path
) -> String
fun<G, V, C, Int W, K...> write_widget(
    G game,
    TextView viewer,
    Wrap<W, K...> widget,
    V value,
    C path
) -> String
fun<G, V, C, K> text_branch(
    G game,
    TextView viewer,
    K widget,
    V value,
    C path,
    Bool first
) -> String
fun<G, V, C, K, Rest...> write_widget(
    G game,
    TextView viewer,
    OwnerOnly<K, Rest...> widget,
    V value,
    C path
) -> String
```

```rlc
fun<G, V, C, R, Function F> text_query(
    G game,
    TextView viewer,
    R out,
    V value,
    C path,
    Call<F> query
) -> Bool
```

A computed value has its own paths. A condition keeps the original path.

```rlc
fun<G, V, C, Function F, K> write_widget(
    G game,
    TextView viewer,
    Computed<F, K> widget,
    V value,
    C path
) -> String
fun<G, V, C, Function F, K, Rest...> write_widget(
    G game,
    TextView viewer,
    When<F, K, Rest...> widget,
    V value,
    C path
) -> String
fun<G, V, C, K> write_widget(
    G game,
    TextView viewer,
    Framed<K> widget,
    V value,
    C path
) -> String
fun<G, V, C, K> write_widget(
    G game,
    TextView viewer,
    Centered<K> widget,
    V value,
    C path
) -> String
fun<G, V, C, Sizes S, K> write_widget(
    G game,
    TextView viewer,
    WithSizes<S, K> widget,
    V value,
    C path
) -> String
fun<G, V, C, Area A, K> write_widget(
    G game,
    TextView viewer,
    Boxed<A, K> widget,
    V value,
    C path
) -> String
fun<G, V, C, K> write_widget(
    G game,
    TextView viewer,
    Unmarked<K> widget,
    V value,
    C path
) -> String
fun<G, V, C, K> write_widget(
    G game,
    TextView viewer,
    InputBlocking<K> widget,
    V value,
    C path
) -> String
fun<G, V, C, K, Tip> write_widget(
    G game,
    TextView viewer,
    WithTooltip<K, Tip> widget,
    V value,
    C path
) -> String
fun<G, V, C, K, H...> write_widget(
    G game,
    TextView viewer,
    WithEvents<K, H...> widget,
    V value,
    C path
) -> String
fun<G, V, C, Int P, K> write_widget(
    G game,
    TextView viewer,
    Scaled<P, K> widget,
    V value,
    C path
) -> String
fun<G, V, C, View S, K> write_widget(
    G game,
    TextView viewer,
    Viewport<S, K> widget,
    V value,
    C path
) -> String
fun<G, V, C, Buttons B, K> write_widget(
    G game,
    TextView viewer,
    WithButtons<B, K> widget,
    V value,
    C path
) -> String
fun<G, V, C, Function F, K> write_widget(
    G game,
    TextView viewer,
    Tinted<F, K> widget,
    V value,
    C path
) -> String
fun<G, V, C, Int M, K> write_widget(
    G game,
    TextView viewer,
    Glides<M, K> widget,
    V value,
    C path
) -> String
fun<G, V, Int N, C, K...> write_widget(
    G game,
    TextView viewer,
    List<K...> widget,
    V[N] value,
    C path
) -> String
fun<G, V, C, StringLiteral File, Int W, Int H> write_widget(
    G game,
    TextView viewer,
    Picture<File, W, H> widget,
    V value,
    C path
) -> String
fun position(Int x, Int y) -> String
fun<G> walk_ui(G game, TextView view, Int target) -> String
```

```rlc
fun<G> describe_ui(G game, TextView view) -> String
```

Describe visible widgets and their enabled interactions in traversal order.

```rlc
fun<G> click_ui(G game, TextView view, Int id) -> Bool
```

Repeat the traversal and invoke the interaction with this snapshot-local ID.

```rlc
fun<G, V, C, A...> write_widget(
    G game,
    TextView view,
    ActionButtons<A...> widget,
    V value,
    C path
) -> String
fun<G, V, C, A...> write_widget(
    G game,
    TextView view,
    LegalButtons<A...> widget,
    V value,
    C path
) -> String
fun<V, Q> text_coordinate(V value, Q selector) -> Int
fun<G, V, C, X, Y, K...> text_point(
    G game,
    TextView view,
    Scatter<X, Y, K...> widget,
    V value,
    C path,
    Int index
) -> String
fun<G, V, Int N, C, X, Y, K...> write_widget(
    G game,
    TextView view,
    Scatter<X, Y, K...> widget,
    BoundedVector<V, N> value,
    C path
) -> String
fun<G, V, C, X, Y, K...> write_widget(
    G game,
    TextView view,
    Scatter<X, Y, K...> widget,
    Vector<V> value,
    C path
) -> String
fun<G, V, K, C> text_item(
    G game,
    TextView view,
    K widget,
    V value,
    C path,
    Int index,
    Int columns
) -> String
```
