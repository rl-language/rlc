# ui.interface

The source of the interface of a game, in Python for pygame or in JavaScript
for a browser.

```rlc
import ui.interface
```

It also imports [`enum_utils`](../enum_utils.md), [`ui.emit_shown`](../ui/emit_shown.md), [`ui.emit_parts`](../ui/emit_parts.md), [`ui.emit_actions`](../ui/emit_actions.md), [`ui.emit_animations`](../ui/emit_animations.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/interface.rl)

## CanvasExport

```rlc
enum CanvasExport:
    apply
    enumerate
    get
    get_current_player
    is_done
    resumption_group
    s
    size
    to_string
```

The Canvas wrapper ABI includes optional hooks and entire overload families.
They cannot be bound to a single Function in every game.

**Satisfies:** [`ByteVectorParsable`](../serialization/to_byte_vector.md#bytevectorparsable), [`ByteVectorSerializable`](../serialization/to_byte_vector.md#bytevectorserializable), [`Enum`](../enum_utils.md#enum), [`Enumerable`](../enumeration.md#enumerable), [`StringParsable`](../string.md#stringparsable), [`StringSerializable`](../string.md#stringserializable).

## Functions

```rlc
fun<T> python_classes(T game) -> String
```

Returns the interface of a game as Python classes, for the base classes of
python/rlc/pygame_ui/base.py.

```rlc
fun<T> javascript_classes(T game) -> String
```

Returns the interface of a game as JavaScript classes, for the base classes
of stdlib/ui/canvas/base.mjs. They read the game through the wrapper that
rlc --javascript writes.

```rlc
fun export_runtime_functions()
```

Keep every overload of the runtime hooks present in this game.

```rlc
fun<G, Language L> write_interface(Emitter<G, L> out, G game) -> String
```

```rlc
fun<G, Language L> emit_game(Emitter<G, L> out, G game) -> Child
```

Writes the classes of the whole game, and returns the widget that shows it.

```rlc
fun<G, Language L> theme_text(Emitter<G, L> out, Colors colors) -> String
```

The colors of a theme that differ from those of the runtimes, or nothing.

```rlc
gen<G, Language L> python_module(
    Emitter<G, L> out,
    String declared,
    String scene,
    String theme
)
gen<G, Language L> javascript_module(
    Emitter<G, L> out,
    String declared,
    String scene,
    String theme
)
```
