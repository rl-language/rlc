# entry.pygame

The generator that `rlc-pygame` runs, which writes the interface of a game as Python
classes for pygame: `rlc GAME.rl --interpret=pygame -o FILE.py`.

```rlc
import entry.pygame
```

It also imports [`string`](../string.md), [`ui.interface`](../ui/interface.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/pygame.rl)

## Functions

```rlc
fun<G> pygame(G game) -> String
```

Returns the source of the interface, in Python.
