# entry.fuzz_ui

The fuzz mode `ui`. It clicks on what the interface of a game shows, and finds what
is wrong with the interface as well as with the game.

```rlc
import entry.fuzz_ui
```

It also imports [`action`](../action.md), [`algorithms.equal`](../algorithms/equal.md), [`algorithms.hash`](../algorithms/hash.md), [`entry.choices`](../entry/choices.md), [`string`](../string.md), [`serialization.print`](../serialization/print.md), [`collections.vector`](../collections/vector.md), [`ui.play`](../ui/play.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/fuzz_ui.rl)

## SeenTarget

```rlc
cls SeenTarget:
    String rule
    String makes
    Bool legal
```

What a target was during a game, to find those that were never legal.

## Fuzzer

```rlc
cls<G, A> Fuzzer:
    Choices choices
    Screen<A> screen
    Vector<A> moves
    Vector<SeenTarget> seen
    Vector<String> problems
    Int steps
```

Plays a game through its interface. Lines that start with # tell what is
wrong.

On the turn of a player it finds the legal actions that no click plays, and when
there is nothing to click at all. It also finds functions of the interface that
change the game.

### Methods of Fuzzer

```rlc
fun say(String command)
```

Prints a command of `play_ui`, when clicks are printed.

```rlc
fun say_action(A action)
```

Prints an action, when actions are printed.

```rlc
fun report(String problem)
```

Prints a problem, once. With an input it stops the program, which is how
libFuzzer learns of it.

```rlc
fun remember_targets()
```

Remembers which targets were there, and which were legal.

```rlc
fun step(G game) -> Bool
```

Plays one step. Returns false when nothing can be done.

```rlc
fun finish() -> Int
```

Prints what to look at after playing. Returns how many problems there were.

## Functions

```rlc
fun<Playable G, A> fuzz_ui(G game, A any, Choices choices) -> Int
```

Clicks where `choices` says. Without an input it starts again when a game ends, and
returns 1 when there are problems. The clicks it prints can be given to `play_ui`, up
to the end of the first game.
