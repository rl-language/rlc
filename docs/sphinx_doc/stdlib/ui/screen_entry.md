# ui.screen_entry

The interface of a game as text, for the command line. It is added next to a game
that declares `play` and has `@classes`:

- `--interpret=show_ui` prints the first screen
- `--interact=play_ui` plays the game from the keyboard
- `--interpret=fuzz_ui` plays at random, and prints what is wrong.

```rlc
import ui.screen_entry
```

It also imports [`ui.play`](../ui/play.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/screen_entry.rl)

## play_ui

```rlc
act play_ui() -> UISession:
    act click(Int target) { can_click(game, viewer, selections, target) }
    act move(Int number) { can_move(game, number) }
    act player(Int number) { number >= -2 }
```

Plays the game from the keyboard. It prints the screen, and then waits for one of
these:

- `click 3` clicks the target 3
- `move 12` plays an action that is listed below the screen, since nothing on the
  screen plays it
- `player 1` shows the screen of player 1, and `player -1` what everyone sees.

## Functions

```rlc
fun show_ui() -> String
```

Prints the first screen, as somebody who only sees what everyone knows.

```rlc
fun session_screen(
    Game game,
    Int viewer,
    Vector<Selection> selections
) -> Screen<AnyGameAction>
```

Returns the screen of a session, without its text.

```rlc
fun session_text(Game game, Int viewer, Vector<Selection> selections) -> String
```

Returns what a session prints.

```rlc
fun can_click(Game game, Int viewer, Vector<Selection> selections, Int target) -> Bool
```

Whether a target is on the screen, and can be clicked.

```rlc
fun click_in_session(Game game, Int viewer, Vector<Selection> selections, Int target)
```

Clicks a target, which changes the game or what is selected.

```rlc
fun can_move(Game game, Int number) -> Bool
```

Whether an action, by its number, is legal.

```rlc
fun move_in_session(Game game, Int number)
```

Plays an action, by its number.

```rlc
fun fuzz_ui() -> Int
```

Plays 100 steps at random, starting again when a game ends. Returns 1 when there
are problems. The commands it prints can be given to `play_ui`, up to the end of
the first game.

```rlc
fun fuzz(Int seed, Int steps) -> Int
```

Plays some steps at random. The same seed always plays the same games.
