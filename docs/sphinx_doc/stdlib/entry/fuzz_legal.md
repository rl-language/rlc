# entry.fuzz_legal

The fuzz mode `legal`, which is the default. It lists the actions that are legal
and plays one of them, so every step is a move of the game.

```rlc
import entry.fuzz_legal
```

It also imports [`action`](../action.md), [`enumeration`](../enumeration.md), [`entry.choices`](../entry/choices.md), [`serialization.print`](../serialization/print.md), [`string`](../string.md), [`collections.vector`](../collections/vector.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/fuzz_legal.rl)

## Functions

```rlc
fun<Playable G, A> fuzz_legal(G game, A any, Choices choices) -> Int
```

Plays the legal actions that `choices` picks. The program stops when a function of
the game fails, and when nothing is legal but the game is not over. Without an
input it starts again when a game ends.

```rlc
fun<G, A> legal_positions(Vector<A> moves, G game) -> Vector<Int>
```

Returns the positions of the actions that are legal now.
