# ui.emittable

Goes through the scene of a game and writes a class for each distinct widget.

Each widget decides here what its class says: its children and the fields
each child receives, the color of a square, the text of a label. `ui.emitter`
writes that in the language of the interface. What the widgets write is in
`ui.emit_shown`, `ui.emit_parts`, `ui.emit_actions` and `ui.emit_animations`.

A class is declared once for each distinct body. Two places of the scene
that produce the same body share it, so the squares of a board are one
class, while a square that is clickable differs from one that is not.

A widget is built with indices, the positions of the elements of the
enclosing collections, outermost first. The PathIndex\<Int, N> that a
simulation_events rule captures is the index N.

```rlc
import ui.emittable
```

It also imports [`string`](../string.md), [`diagnostics`](../diagnostics.md), [`collections.vector`](../collections/vector.md), [`ui.scene`](../ui/scene.md), [`ui.emitter`](../ui/emitter.md), [`ui.clicks`](../ui/clicks.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/emittable.rl)

## Emittable

```rlc
trait<Language L, V, T> Emittable:
    fun<G, C, P> emit(Emitter<G, L> out, T widget, V value, Cursor<C, P> cursor) -> Emitted
```

A widget T that shows a V, which can be written in the language L. `emit`
returns its class.

## HasEvents

```rlc
trait<T> HasEvents:
    fun<G, Language L> add_own_clicks(Emitter<G, L> out, T widget, Vector<ResolvedClick> clicks)
```

A widget that has its own events, as `Button` and `WithEvents`.

**Satisfied by:** [`Button`](../ui/drawable.md#button), [`WithEvents`](../ui/drawable.md#withevents).

## Cursor

```rlc
cls<C, P> Cursor:
    C path
    P handlers
    String code
```

Where a widget is: the path C of its value, how the language reads the value,
and the events P of simulation_events that no widget around it took. Layout
widgets pass it on unchanged.

## Functions

```rlc
fun<G, Language L, StringLiteral Title, H...> add_own_clicks(
    Emitter<G, L> out,
    Button<Title, H...> widget,
    Vector<ResolvedClick> clicks
)
fun<G, Language L, K, H...> add_own_clicks(
    Emitter<G, L> out,
    WithEvents<K, H...> widget,
    Vector<ResolvedClick> clicks
)
```

## The path of a value

### PathSteps

```rlc
cls<Steps...> PathSteps:
    Steps steps...
```

### FieldPaths

```rlc
cls<Paths...> FieldPaths:
    Paths paths...
```

### PathField

```rlc
cls<StringLiteral Name> PathField
```

A field step of a path, as path_steps gives it.

**Satisfies:** [`FieldStep`](#fieldstep).

#### Functions on PathField

```rlc
fun<StringLiteral Name> step_name(PathField<Name> step) -> StringLiteral
```

### FieldStep

```rlc
trait<T> FieldStep:
    fun step_name(T step) -> StringLiteral
```

A step of a path that is a field.

**Satisfied by:** [`PathField`](#pathfield).

### Functions

```rlc
fun steps_type(type P) -> type
fun paths_type(type C) -> type
```

```rlc
fun<G, Language L, P> path_name(Emitter<G, L> out, P path) -> String
```

BoardSlots for Game.board.slots\[i0\]\[i1\], the root type without fields.

```rlc
fun<P> path_text(P path) -> String
```

Game.board.slots\[i0\]\[i1\]

```rlc
fun<G, Language L, C, P, F> at_field(
    Emitter<G, L> out,
    Cursor<C, P> cursor,
    F path,
    StringLiteral name
) -> Cursor<F, P>
```

## The events of the values

### PendingEvents

```rlc
cls<E, Older...> PendingEvents:
    E newest
    Older previous...
```

The first field is the newest rule of simulation_events. Older rules follow
it in reverse order.

### Functions

```rlc
fun pending_events(type V, type P) -> type
fun child_events(type K, type P) -> type
fun<G, Language L, V, T> enter_simulation(Emitter<G, L> out, V path, T value)
fun<G, Language L, V> leave_simulation(Emitter<G, L> out, V path)
```

```rlc
fun<G, Language L, E> append_clicks(
    Emitter<G, L> out,
    E event,
    Vector<ResolvedClick> clicks
)
```

Appends the clicks of some events, one for each button.

```rlc
fun<G, Language L, K, P> widget_clicks(
    Emitter<G, L> out,
    K widget,
    P pending
) -> Vector<ResolvedClick>
```

Returns the clicks on a widget: those of its rules, its own, and those of the
values that wait for a widget that is `Clickable`.

## Traversal

```rlc
fun<G, Language L, T, C, P> emit_value(
    Emitter<G, L> out,
    T value,
    Cursor<C, P> cursor
) -> Emitted
```

Writes the class of the widget that to_scene gives to a value.

```rlc
fun<G, Language L, K, V, C, P> emit_shown(
    Emitter<G, L> out,
    K widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

Writes the class of a widget that shows a new value, whose events wait for a
widget that takes them.

```rlc
fun<G, Language L, K, V, C, P> emit_widget(
    Emitter<G, L> out,
    K widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

Writes the class of a widget with the clicks on it. Its name is made of its
caption, or of the path it shows, and of its kind.

```rlc
fun<G, Language L, K, V, C, P> emit_inside(
    Emitter<G, L> out,
    K widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

Writes the class of a widget without its clicks.

```rlc
fun<G, Language L, K, V> emit_alone(
    Emitter<G, L> out,
    K widget,
    V value,
    StringLiteral location
) -> Child
```

Writes the class of a widget that shows a value that is not a part of the
game, as an action.

## Children

```rlc
fun<G, Language L> children_of(
    Emitter<G, L> out,
    Vector<Emitted> widgets
) -> Vector<Child>
```

Returns the children, with attributes made distinct.

```rlc
fun<G, Language L, K, V, C, P> widgets_in(
    Emitter<G, L> out,
    K widget,
    V value,
    Cursor<C, P> cursor
) -> Vector<Child>
```

Writes the classes of the widgets in the fields of `widget`, which show the
same value, and returns them.

```rlc
fun<G, Language L, K, V, C, P> add_widgets_in(
    Emitter<G, L> out,
    Emitted made,
    K widget,
    V value,
    Cursor<C, P> cursor
)
```

Adds to a class the widgets in the fields of `widget`.
