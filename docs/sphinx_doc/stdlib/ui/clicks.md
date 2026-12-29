# ui.clicks

Checks the clicks of the events of a widget, and writes what they do.

```rlc
import ui.clicks
```

It also imports [`action`](../action.md), [`range`](../range.md), [`string`](../string.md), [`diagnostics`](../diagnostics.md), [`collections.vector`](../collections/vector.md), [`ui.emitter`](../ui/emitter.md), [`ui.screen`](../ui/screen.md), [`ui.ui_value`](../ui/ui_value.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/clicks.rl)

## SelectsValue

```rlc
trait<T> SelectsValue:
    fun selection_name(T select) -> StringLiteral
```

What `Select` has, to tell it from the actions.

**Satisfied by:** [`Select`](../ui/event.md#select).

## FunctionAction

```rlc
trait<T> FunctionAction:
    fun action_is_member(T action) -> Bool
    fun action_function(T action) -> StringLiteral
    fun<G, Language L> check_action_function(Emitter<G, L> out, T action, Int count)
    fun<G, A> returned_action(Screen<A> screen, G game, T action, ActionNumbers numbers, ClickTarget<A> target, String effect) -> String
```

What `ActionFrom` has, to tell it from the actions.
`returned_action` fills a target with what the function returns, and returns what the
click does as text.

**Satisfied by:** [`ActionFrom`](../ui/event.md#actionfrom).

## The numbers of an action

```rlc
fun is_open(type T) -> Bool
```

Whether a click can give T by giving each of its fields. Classes that hold
arrays, alternatives or pointers, as String and Vector do, are not opened.

```rlc
fun<T> is_single_number(T argument) -> Bool
```

Whether an argument is a single number for a click.

```rlc
fun<G, Language L> variable_name(
    Emitter<G, L> out,
    String path,
    Vector<String> taken
) -> String
```

position_x for position.x, unless another number has that name already or the
language does not accept it.

```rlc
fun<G, Language L, T> append_numbers(
    Emitter<G, L> out,
    T argument,
    String path,
    ResolvedClick click
)
```

Appends the numbers inside an argument of an action, which is one itself or a
class made of them: position.x and position.y for a position.

## Making a click

```rlc
fun<G, Language L, A, E> click_of(
    Emitter<G, L> out,
    A action,
    E event,
    Int button
) -> ResolvedClick
```

Returns the click that gives the values in `event` to `action`.

```rlc
fun<G, Language L, A> click_with(
    Emitter<G, L> out,
    A action,
    Vector<ValueCode> arguments,
    Int button
) -> ResolvedClick
```

Returns the click that gives `arguments` to `action`.

## The methods of a widget

```rlc
gen<G, Language L> python_click(Emitter<G, L> out, ResolvedClick click, String made)
gen<G, Language L> javascript_click(Emitter<G, L> out, ResolvedClick click, String made)
```

```rlc
fun<G, Language L> assigned_number(
    Emitter<G, L> out,
    Bool python,
    String path,
    ValueRange range,
    Bool boolean,
    String code
) -> String
```

The line that stores a number in the action.

```rlc
fun<G, Language L> click_text(Emitter<G, L> out, ResolvedClick click) -> String
```

What a click does when its button is pressed. A Select click selects its
argument. A click on a function of the game has the action that it returns,
and one on an action builds it. The runtime applies the action when it is
legal. An action is not legal while an argument has no value.

```rlc
gen<G, Language L> python_actions(Emitter<G, L> out, Vector<String> clicks)
gen<G, Language L> javascript_actions(Emitter<G, L> out, Vector<String> clicks)
gen<G, Language L> python_first_legal(
    Emitter<G, L> out,
    Vector<String> clicks,
    String calls
)
gen<G, Language L> javascript_first_legal(
    Emitter<G, L> out,
    Vector<String> clicks,
    String calls
)
```

```rlc
fun<G, Language L> add_click_methods(
    Emitter<G, L> out,
    Emitted made,
    Vector<ResolvedClick> clicks
)
```

Adds to a class the buttons it reacts to, the method that builds what a click
does, and the one that tells whether the widget is selected, when a click
selects it.
