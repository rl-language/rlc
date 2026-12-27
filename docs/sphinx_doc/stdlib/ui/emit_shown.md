# ui.emit_shown

What the widgets that show a single value write: texts, shapes and pictures.

```rlc
import ui.emit_shown
```

It also imports [`ui.emittable`](../ui/emittable.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/emit_shown.rl)

## Functions

```rlc
fun<G, Language L, V, C, P, Text T> emit(
    Emitter<G, L> out,
    Label<T> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Int Width> emit(
    Emitter<G, L> out,
    Paragraph<Width> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P> emit(
    Emitter<G, L> out,
    EnumLabel widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Style S> emit(
    Emitter<G, L> out,
    Square<S> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, StringLiteral Title> emit(
    Emitter<G, L> out,
    Caption<Title> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

```rlc
fun<G, Language L> caption_class(Emitter<G, L> out, String title) -> Emitted
```

Starts the class of a fixed text.

```rlc
fun<G, Language L, V, C, P> emit(
    Emitter<G, L> out,
    Unseen widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

```rlc
fun<G, Language L> add_circle(Emitter<G, L> out, Emitted made, Circle circle)
```

Adds how a circle is drawn.

```rlc
fun<G, Language L, V, C, P, Circle Drawn> emit(
    Emitter<G, L> out,
    Ring<Drawn> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

```rlc
fun<G, Language L> add_depth(Emitter<G, L> out, Emitted made, Color fade, Int shadow)
```

Adds the second color of a background and its shadow, when it has them.

```rlc
fun<G, Language L> add_size(Emitter<G, L> out, Emitted made, Int width, Int height)
```

Adds the size of a widget in pixels.

```rlc
fun<G, Language L, V, C, P, Rectangle R> emit(
    Emitter<G, L> out,
    Filled<R> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, StringLiteral File, Int Width, Int Height> emit(
    Emitter<G, L> out,
    Picture<File, Width, Height> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, StringLiteral Pattern, Int Width, Int Height> emit(
    Emitter<G, L> out,
    PictureOf<Pattern, Width, Height> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```
