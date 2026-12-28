# ui.emit_animations

What the widgets of animations write.

```rlc
import ui.emit_animations
```

It also imports [`ui.emittable`](../ui/emittable.md), [`ui.emit_shown`](../ui/emit_shown.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/emit_animations.rl)

## Functions

```rlc
fun<G, Language L, V, Q> pixel_field(Emitter<G, L> out, V value, Q selector) -> String
```

Returns the wrapper field name after checking the path and its pixel type.

```rlc
fun<G, Language L, V, C, P, A, Function F> emit(
    Emitter<G, L> out,
    Animation<A, F> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Int Milliseconds, K> emit(
    Emitter<G, L> out,
    Lasts<Milliseconds, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Int Milliseconds, K> emit(
    Emitter<G, L> out,
    Delayed<Milliseconds, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Start, End, K> emit(
    Emitter<G, L> out,
    Travels<Start, End, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, At, Int Pixels, K> emit(
    Emitter<G, L> out,
    Rises<At, Pixels, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Function F, K> emit(
    Emitter<G, L> out,
    Follows<F, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, At, Circle Drawn> emit(
    Emitter<G, L> out,
    Expands<At, Drawn> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```
