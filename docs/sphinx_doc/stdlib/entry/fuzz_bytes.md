# entry.fuzz_bytes

The fuzz mode `bytes`. It makes actions out of any bytes and skips those that are
not legal. Use it when the actions cannot be listed, as with an argument that is an
`Int`.

```rlc
import entry.fuzz_bytes
```

It also imports [`action`](../action.md), [`entry.choices`](../entry/choices.md), [`serialization.print`](../serialization/print.md), [`string`](../string.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/fuzz_bytes.rl)

## Functions

```rlc
fun<Playable G, A> fuzz_bytes(G game, A any, Choices choices) -> Int
```

Plays the actions that `choices` spells, byte after byte. The program stops when a
function of the game fails. Without an input it starts again when a game ends.
