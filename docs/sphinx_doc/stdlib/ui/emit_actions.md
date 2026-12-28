# ui.emit_actions

What the widgets made from actions write: buttons, and the targets of
ActionSpots.

```rlc
import ui.emit_actions
```

It also imports [`ui.emittable`](../ui/emittable.md), [`ui.emit_shown`](../ui/emit_shown.md), [`ui.emit_parts`](../ui/emit_parts.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/emit_actions.rl)

## Functions

```rlc
fun<G, Language L, V, C, P, StringLiteral Title, Handlers...> emit(
    Emitter<G, L> out,
    Button<Title, Handlers...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

```rlc
fun<G, Language L> button_class(Emitter<G, L> out, String title) -> Emitted
```

Starts the class of a button with a title.

```rlc
fun<G, Language L, V, C, P> emit(
    Emitter<G, L> out,
    ActionTitle widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

## Where the arguments come from

### ActionNumber

```rlc
cls ActionNumber:
    ValueCode value
    Vector<String> names
```

A number of an action, with the value that the rules of `argument` give it. It
has a button for each value when that is its own. `names` are the names of
the values.

### Functions

```rlc
fun<T> count_numbers(T given) -> Int
```

```rlc
fun<G, Language L, A, T, C> append_action_numbers(
    Emitter<G, L> out,
    A action,
    T given,
    C path,
    Vector<ActionNumber> numbers
)
```

Appends the numbers inside an argument of the action A. A rule for the
argument gives its only number. Without one, each field has its own rule.

```rlc
fun<G, Language L, A> action_numbers(
    Emitter<G, L> out,
    A action
) -> Vector<ActionNumber>
```

```rlc
fun<G, Language L, A> action_click(
    Emitter<G, L> out,
    A action,
    Vector<ActionNumber> numbers
) -> ResolvedClick
```

Returns the click of an action with the values that its rules give.

## Buttons

```rlc
fun<G, Language L, A> append_buttons(
    Emitter<G, L> out,
    A action,
    Vector<Emitted> widgets
)
```

Appends the buttons of an action: one, or one for each value of the argument
that has its own.

```rlc
fun<G, Language L, A, C> action_face(Emitter<G, L> out, A action, C path) -> Child
```

Writes the widget that button_content gives to the button of an action, or
nothing for one that shows its title.

```rlc
gen<G, Language L> python_shown_action(
    Emitter<G, L> out,
    StringLiteral action,
    String assigned
)
gen<G, Language L> javascript_shown_action(
    Emitter<G, L> out,
    StringLiteral action,
    String assigned
)
```

```rlc
fun<G, Language L, A> action_button(
    Emitter<G, L> out,
    A action,
    ResolvedClick click,
    String title,
    Child content,
    String assigned
) -> Emitted
```

Declares a button that shows its title, or `content`, which receives the
action after the line `assigned`.

```rlc
fun<G, Language L, K> add_buttons(Emitter<G, L> out, Emitted made, K widget)
fun<G, Language L, V, C, P, Actions...> emit(
    Emitter<G, L> out,
    ActionButtons<Actions...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, Actions...> emit(
    Emitter<G, L> out,
    LegalButtons<Actions...> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```

## A target for each value

### ActionTargets

```rlc
cls ActionTargets:
    ResolvedClick click
    Vector<String> ranges
    Vector<String> arguments
```

The click of the targets of an action, and the values that each of the
arguments with a value of their own has.

### Functions

```rlc
fun<G, Language L, A> action_targets(Emitter<G, L> out, A action) -> ActionTargets
fun<G, Language L, A, K> spots_class(
    Emitter<G, L> out,
    A action,
    K widget,
    ActionTargets targets,
    String pixel
) -> Emitted
fun<G, Language L, V, C, P, A, Function X, Function Y, K> emit(
    Emitter<G, L> out,
    ActionSpots<A, X, Y, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
fun<G, Language L, V, C, P, A, Function F, K> emit(
    Emitter<G, L> out,
    ActionSpotsAt<A, F, K> widget,
    V value,
    Cursor<C, P> cursor
) -> Emitted
```
