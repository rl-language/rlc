# entry.fuzz_legal

The fuzz mode `legal`, which is the default. It looks for the actions that are
legal and plays one of them, so every step is a move of the game.

It lists the actions and asks `can apply` about each. When a validator can produce
an argument, with a function `from_random`, the values of that argument are not
listed: see `entry.fuzzer_choices`.

```rlc
import entry.fuzz_legal
```

It also imports [`action`](../action.md), [`enumeration`](../enumeration.md), [`entry.fuzzing`](../entry/fuzzing.md), [`entry.fuzzer_choices`](../entry/fuzzer_choices.md), [`serialization.print`](../serialization/print.md), [`collections.vector`](../collections/vector.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/fuzz_legal.rl)

## Functions

```rlc
fun<Playable G, A, Groups, Any> fuzz_legal(
    G game,
    A any,
    Groups groups,
    Any validators,
    Vector<Byte> input,
    Int printed
)
```

Plays the legal actions that the bytes of `input` pick. The program stops when a
function of the game fails, and when nothing is legal but the game is not over.
