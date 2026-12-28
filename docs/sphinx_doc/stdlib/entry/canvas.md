# entry.canvas

The generator of the interface of a game for a browser, as JavaScript classes that draw
on a canvas: `rlc GAME.rl --interpret=canvas -o FILE.mjs`.

```rlc
import entry.canvas
```

It also imports [`string`](../string.md), [`ui.interface`](../ui/interface.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/canvas.rl)

## Functions

```rlc
fun<G> canvas(G game) -> String
```

Returns the source of the interface, in JavaScript.
