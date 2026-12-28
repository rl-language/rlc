# ui.targets

What a click does now, for `ui.show`. `ui.clicks` writes the code that finds it
in the generated interfaces.

```rlc
import ui.targets
```

It also imports [`action`](../action.md), [`string`](../string.md), [`collections.vector`](../collections/vector.md), [`ui.clicks`](../ui/clicks.md), [`ui.screen`](../ui/screen.md), [`ui.ui_value`](../ui/ui_value.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/targets.rl)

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
fun<T> take_numbers(T argument, Vector<Int> numbers, Int position) -> Bool
```

Writes numbers in the fields of an argument, in order, starting from the one at
`position`. Returns whether the argument can have them.

```rlc
fun<G, A, M> play_with(Screen<A> screen, G game, ClickTarget<A> target, M move)
```

Makes a target play an action, if it is legal.

```rlc
fun<G, A, M> target_with(
    Screen<A> screen,
    G game,
    M action,
    Vector<GivenNumber> given,
    Int button
) -> ClickTarget<A>
```

Returns what a click does that gives some numbers to `action`.

```rlc
fun<G, A, M, E> target_of(
    Screen<A> screen,
    G game,
    M action,
    E event,
    Int button
) -> ClickTarget<A>
```

Returns what a click does that gives the values in `event` to `action`.
