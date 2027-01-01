# entry.canvas_editor

The canvas interface with the source positions of its rules, for an editor
that opens them: `rlc GAME.rl --interpret=canvas_editor -o FILE.mjs`.
sourceAt of stdlib/ui/canvas/base.mjs finds the one under the mouse.

```rlc
import entry.canvas_editor
```

It also imports [`string`](../string.md), [`ui.interface`](../ui/interface.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/canvas_editor.rl)

## Functions

```rlc
fun<G> canvas_editor(G game) -> String
```
