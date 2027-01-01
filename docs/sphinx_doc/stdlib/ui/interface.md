# ui.interface

The source of the interface of a game, in Python for pygame or in JavaScript
for a browser.

```rlc
import ui.interface
```

It also imports [`ui.emit_shown`](../ui/emit_shown.md), [`ui.emit_parts`](../ui/emit_parts.md), [`ui.emit_actions`](../ui/emit_actions.md), [`ui.emit_animations`](../ui/emit_animations.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/interface.rl)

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
fun<T> javascript_classes_with_sources(T game) -> String
```

The same classes, which also say where the rules behind each widget are:
see sourceAt of stdlib/ui/canvas/base.mjs.

```rlc
fun<T> check_interface(T game)
```

Finds the mistakes in the interface of a game that `rlc-pygame` finds, such as a rule
of `simulation_events` without a widget to click. It writes nothing.

```rlc
fun export_runtime_functions()
```

Keeps the functions that stdlib/ui/canvas/base.mjs and the wrapper call in
every game, if the game has them. A call that is added there needs its name
here.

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
