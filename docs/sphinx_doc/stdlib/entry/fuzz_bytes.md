# entry.fuzz_bytes

The fuzz mode `bytes`. It makes actions out of any bytes and skips those that are
not legal. Use it when the actions cannot be listed, as with an argument that is an
`Int`.

```rlc
import entry.fuzz_bytes
```

It also imports [`action`](../action.md), [`collections.vector`](../collections/vector.md), [`entry.fuzzing`](../entry/fuzzing.md), [`serialization.print`](../serialization/print.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/fuzz_bytes.rl)

## Functions

```rlc
fun<Playable G, A> fuzz_bytes(G game, A any, Vector<Byte> input, Int printed)
```

Plays the actions that the bytes of `input` spell. The program stops when a
function of the game fails.
