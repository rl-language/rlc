# ui.targets

What a click does now, for `ui.show`. `ui.clicks` writes the code that finds it
in the generated interfaces.

```rlc
import ui.targets
```

It also imports [`action`](../action.md), [`string`](../string.md), [`collections.vector`](../collections/vector.md), [`ui.clicks`](../ui/clicks.md), [`ui.screen`](../ui/screen.md), [`ui.ui_value`](../ui/ui_value.md), [`ui.values`](../ui/values.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/targets.rl)

## GivenNumbers

```rlc
cls GivenNumbers:
    ActionNumbers numbers
    # those that are what is selected, and those that can be any
    Bool[MAX_NUMBERS] are_selected
    Bool[MAX_NUMBERS] can_be_any
    # whether some of them is not known
    Bool unknown
    # the name of what is selected, if some depends on it
    Bool is_selected
    StringLiteral selection
    # whether something else than the numbers depends on what is selected
    Bool depends
```

The numbers that a rule gives to an action, and what they depend on.

### Methods of GivenNumbers

```rlc
fun append(GivenNumber given)
```

```rlc
fun add_selection(StringLiteral name)
```

Says that the last number is what is selected under a name.

## Functions

```rlc
fun action_title(StringLiteral action, StringLiteral game) -> String
```

"Begin move" for GameBeginMove, an action of Game.

```rlc
fun<M> action_text(M move) -> String
```

The text of an action, as `GameMark {x: 1, y: 0}`.

```rlc
fun<A, M> store_action(A any, M move)
```

Copies an action in a value that holds any action of the game.

```rlc
fun<T> take_numbers(T argument, ActionNumbers numbers, Int position) -> Bool
```

Writes numbers in the fields of an argument, in order, starting from the one at
`position`. Returns whether the argument can have them.

```rlc
fun<T> read_numbers(T argument, ActionNumbers numbers)
```

Reads the numbers in the fields of an argument, in the same order.

```rlc
fun<G, A, M> play_with(Screen<A> screen, G game, ClickTarget<A> target, M move)
```

Makes a target play an action, if it is legal.

```rlc
fun<A> add_target(Screen<A> screen, ClickTarget<A> target, String effect)
```

Adds a target to the current widget, unless only the legal ones are wanted and it is
not.

```rlc
fun<G, A, M, E> add_target_of(Screen<A> screen, G game, M action, E event, Int button)
```

Adds what a click does that gives the values in `event` to `action`.

```rlc
fun<G, A, M> add_after_selecting(
    Screen<A> screen,
    G game,
    M action,
    GivenNumbers given,
    Int box,
    Int button
)
```

Keeps what a click could play after something else is selected.
`box` is as in `ClickAfterSelecting`.

```rlc
fun<G, A, M> add_click(
    Screen<A> screen,
    G game,
    M action,
    GivenNumbers given,
    Int button
)
```

Adds what a click does that gives some numbers to `action`.

```rlc
fun<M> take_all_numbers(M move, ActionNumbers numbers) -> Bool
```

Writes numbers in the fields of an action. Returns whether it can have them, and no
more.
