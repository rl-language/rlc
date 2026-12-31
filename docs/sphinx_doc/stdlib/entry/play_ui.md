# entry.play_ui

`rlc GAME.rl --interpret=play_ui` plays a game through its interface, as text. It
prints the screen, and then reads one of these commands:

- `click 3` clicks the target 3
- `move 12` plays an action that is listed below the screen, since nothing on the
  screen plays it
- `player 1` shows the screen of player 1, and `player -1` what everyone sees
- `quit` stops.

```rlc
import entry.play_ui
```

It also imports [`action`](../action.md), [`collections.vector`](../collections/vector.md), [`string`](../string.md), [`serialization.print`](../serialization/print.md), [`ui.interface`](../ui/interface.md), [`ui.play`](../ui/play.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/play_ui.rl)

## UISession

```rlc
cls<A> UISession:
    Int viewer
    Vector<Selection> selections
    KnownActions<A> known
    Bool is_over
```

Who is looking at a game, and what is selected.

### Methods of UISession

```rlc
fun<G> look(G game) -> String
```

Returns the screen and what can be done.

```rlc
fun<G> command(G game, String line) -> Bool
```

Does what a command says. Returns false when it cannot be done.

```rlc
fun<G> click(G game, Int target) -> Bool
```

Clicks a target, which changes the game or what is selected.

```rlc
fun<G> move(G game, Int number) -> Bool
```

Plays an action, by its number.

## Functions

```rlc
fun<G, A, Groups, Any> play_ui(G game, A any, Groups groups, Any validators) -> Int
```

Plays until the game is over, or there are no more commands. Returns 1 when one of
the commands could not be done.

```rlc
fun reads_command(String line, String name, Int number) -> Bool
```

Whether a line is a command followed by a number, which is written in `number`.
