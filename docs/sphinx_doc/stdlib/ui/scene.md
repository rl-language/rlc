# ui.scene

Draws a game in a window or in a browser.

You say how each part of the game looks and what a click on it does, and RLC
writes the interface. These rules are enough for tic-tac-toe:

**Example:**

```rl
import ui.scene

using Mark = Switch<
    Square<Style{}>,
    Square<Style{text: "X", color: red}>,
    Square<Style{text: "O", color: blue}>
>

map to_scene:
    Game.board -> Grid2D
    Game.board[Int][Int] -> Mark

map simulation_events:
    for<X, Y> Game.board[Y][X] -> OnClick<GameMark, X, Y>
```

Draw the marks and outline playable squares.

| Before | After |
| --- | --- |
| ![scene before](../../imgs/ui/reference/scene_before.png) | ![scene after](../../imgs/ui/reference/scene_after.png) |

This module imports four others:

- `ui.drawable` has what you can draw, for the rules of `to_scene`
- `ui.event` has what a click does, for the rules of `simulation_events`
- `ui.ui_value` has the numbers that a click passes to an action
- `ui.theme` has the colors, the sizes and the fonts.

```rlc
import ui.scene
```

It also imports [`ui.theme`](../ui/theme.md), [`ui.drawable`](../ui/drawable.md), [`ui.event`](../ui/event.md), [`ui.ui_value`](../ui/ui_value.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/scene.rl)
