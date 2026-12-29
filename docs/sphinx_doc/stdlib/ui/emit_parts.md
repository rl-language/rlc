# ui.emit_parts

What the widgets that arrange others write: rows and columns, fields,
collections, and those that show something part of the time.

```rlc
import ui.emit_parts
```

It also imports [`ui.emittable`](../ui/emittable.md), [`ui.emit_shown`](../ui/emit_shown.md), [`ui.signatures`](../ui/signatures.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/emit_parts.rl)

## Layout

```rlc
fun<G, Language L, V, C, P, Kinds...> emit(
    Emitter<G, L> out,
    Column<Kinds...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Kinds...> emit(
    Emitter<G, L> out,
    Row<Kinds...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Kinds...> emit(
    Emitter<G, L> out,
    Layers<Kinds...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, K> emit(
    Emitter<G, L> out,
    Framed<K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, K> emit(
    Emitter<G, L> out,
    Unmarked<K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, K> emit(
    Emitter<G, L> out,
    InputBlocking<K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Int Width, Kinds...> emit(
    Emitter<G, L> out,
    Wrap<Width, Kinds...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, StringLiteral Title, K> emit(
    Emitter<G, L> out,
    Titled<Title, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

```rlc
fun<G, Language L> titled_class(Emitter<G, L> out, String title, Child child) -> Emitted
```

Starts the class of a widget with a text before it.

```rlc
fun<G, Language L> add_pixels(
    Emitter<G, L> out,
    Vector<String> entries,
    StringLiteral name,
    Size given
)
```

Adds a size that is not that of the theme.

```rlc
fun<G, Language L, V, C, P, Sizes S, K> emit(
    Emitter<G, L> out,
    WithSizes<S, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Buttons B, K> emit(
    Emitter<G, L> out,
    WithButtons<B, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Area A, K> emit(
    Emitter<G, L> out,
    Boxed<A, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, StringLiteral Name, K> emit(
    Emitter<G, L> out,
    Tooltip<Name, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, K, Tip> emit(
    Emitter<G, L> out,
    WithTooltip<K, Tip> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Int Percent, K> emit(
    Emitter<G, L> out,
    Scaled<Percent, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, View S, K> emit(
    Emitter<G, L> out,
    Viewport<S, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, K, Handlers...> emit(
    Emitter<G, L> out,
    WithEvents<K, Handlers...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

## What a function returns, and what one player sees

```rlc
fun<G, Language L, V, Function F> asks_game(
    Emitter<G, L> out,
    V value,
    Call<F> asked
) -> Bool
```

Whether F takes the whole game instead of the shown value.

```rlc
fun<G, Language L, V, Function F> add_function(
    Emitter<G, L> out,
    Emitted made,
    V value,
    Call<F> asked
)
```

Adds the function that a widget calls, F, and what it takes.

```rlc
fun<G, Language L, K, V, C, P> add_one_or_other(
    Emitter<G, L> out,
    Emitted made,
    K widget,
    V value,
    Cursor<C, P> cursor
)
```

Adds the widgets of one that shows the first or the second.

```rlc
fun<G, Language L, V, C, P, Function F, K, Otherwise...> emit(
    Emitter<G, L> out,
    When<F, K, Otherwise...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Kinds...> emit(
    Emitter<G, L> out,
    Switch<Kinds...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

```rlc
fun<G, Language L, V, C, P> emit(
    Emitter<G, L> out,
    CurrentValue widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

One widget for each type, in order. Each gets the value that is held, and is
found by its type, since the place is that of the whole variable.

```rlc
fun<G, Language L, T, C, P> emit_held(
    Emitter<G, L> out,
    T option,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, K, Otherwise...> emit(
    Emitter<G, L> out,
    OwnerOnly<K, Otherwise...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

```rlc
fun<G, Language L, Function F, K, C, P> add_result(
    Emitter<G, L> out,
    Emitted made,
    K widget,
    Call<F> asked,
    String code,
    Cursor<C, P> cursor
)
```

Adds the widget of what F returns, which the language reads with `code`.

```rlc
fun<G, Language L, V, C, P, Function F, K> emit(
    Emitter<G, L> out,
    Computed<F, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Function F, K, Args...> emit(
    Emitter<G, L> out,
    ComputedFor<F, K, Args...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Function F, Circle Drawn, K> emit(
    Emitter<G, L> out,
    Disc<F, Drawn, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Function F, K> emit(
    Emitter<G, L> out,
    Tinted<F, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Function F, Stroke S> emit(
    Emitter<G, L> out,
    Polygon<F, S> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

## Fields

```rlc
fun<G, Language L, V, C, P, Q, Kinds...> emit(
    Emitter<G, L> out,
    Field<Q, Kinds...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

A field is not a widget: its parent passes the field to the widget of
the field.

```rlc
fun<G, Language L, V, C, P, Kinds...> emit(
    Emitter<G, L> out,
    Fields<Kinds...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

Each field but the frame's resume index after its name, in a column.

```rlc
fun<G, Language L, V, C, P> emit(
    Emitter<G, L> out,
    Unnamed widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

Each field in a column. A field that is alone needs no column: its parent
passes the field to its widget, as for `Field`.

```rlc
fun<A, B> same_field(A relative, B selector) -> Bool
```

```rlc
fun<G, Language L, V, C, P, Paths...> emit(
    Emitter<G, L> out,
    NamedFields<Paths...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

The selected fields, in the order of the paths.

```rlc
fun<G, Language L, F, C, P> titled_field(
    Emitter<G, L> out,
    F field,
    String name,
    Cursor<C, P> cursor
) -> Emitted
```

## Collections

```rlc
fun<G, Language L, K, T, C, P> emit_element(
    Emitter<G, L> out,
    K widget,
    T element,
    Cursor<C, P> cursor
) -> Emitted
```

Writes the class of a part of a value, with the widget given in `widget` if
there is one, otherwise with that of its type.

```rlc
fun<G, Language L, K, T, C, P> item_of(
    Emitter<G, L> out,
    K widget,
    T element,
    String code,
    Cursor<C, P> cursor
) -> Child
```

Writes the class of the elements of a collection, which the language reads
with `code`.

```rlc
fun<G, Language L, K, T, C, P> list_item(
    Emitter<G, L> out,
    K widget,
    T element,
    Cursor<C, P> cursor
) -> Child
```

As `item_of`, for the elements of a list, a vector or an array.

```rlc
fun<G, Language L, C, P, Int Columns, T, Int N, Kinds...> emit(
    Emitter<G, L> out,
    Grid<Columns, Kinds...> widget,
    T[N] value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, C, P, T, Int Columns, Int Rows> emit(
    Emitter<G, L> out,
    Grid2D widget,
    T[Columns][Rows] value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Kinds...> emit(
    Emitter<G, L> out,
    List<Kinds...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, X, Y, Kinds...> emit(
    Emitter<G, L> out,
    Scatter<X, Y, Kinds...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

## Elements at the pixels that functions of the game give

```rlc
fun<G, Language L, Function F> with_viewer(
    Emitter<G, L> out,
    Call<F> asked,
    Vector<String> arguments,
    StringLiteral result,
    Bool valid
) -> Vector<String>
```

Returns the arguments of a function, with the viewer after them when it takes
one more. F returns `result`.

```rlc
fun<G, Language L, Function X, Function Y> pixel_code(
    Emitter<G, L> out,
    Call<X> x,
    Call<Y> y,
    Vector<String> arguments
) -> String
```

The pixel that X and Y give from the game and the arguments.

```rlc
fun<G, Language L, Function F> pixel_code(
    Emitter<G, L> out,
    Call<F> position,
    Vector<String> arguments
) -> String
```

The pixel that F gives from the game and the arguments.

```rlc
fun<G, Language L> element_arguments(Emitter<G, L> out) -> Vector<String>
```

What the functions of a Placed take after the game: the index of the
element, after those of the enclosing collections in an EveryIndex.

```rlc
fun<G, Language L, K, V, C, P> placed_class(
    Emitter<G, L> out,
    K widget,
    V value,
    String pixel,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Function X, Function Y, Kinds...> emit(
    Emitter<G, L> out,
    Placed<X, Y, Kinds...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Function F, Kinds...> emit(
    Emitter<G, L> out,
    PlacedAt<F, Kinds...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, K> emit(
    Emitter<G, L> out,
    Stacked<K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, K> emit(
    Emitter<G, L> out,
    Centered<K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Int Milliseconds, K> emit(
    Emitter<G, L> out,
    Glides<Milliseconds, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, K> emit(
    Emitter<G, L> out,
    EveryIndex<K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```
