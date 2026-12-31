# entry.fuzz_ui

The fuzz mode `ui`. It clicks on what the interface of a game shows, and finds what
is wrong with the interface as well as with the game.

```rlc
import entry.fuzz_ui
```

It also imports [`action`](../action.md), [`enumeration`](../enumeration.md), [`algorithms.equal`](../algorithms/equal.md), [`algorithms.hash`](../algorithms/hash.md), [`entry.fuzzing`](../entry/fuzzing.md), [`string`](../string.md), [`serialization.print`](../serialization/print.md), [`collections.vector`](../collections/vector.md), [`ui.play`](../ui/play.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/fuzz_ui.rl)

## Fuzzer

```rlc
cls<G, A, Groups> Fuzzer:
    Vector<Byte> input
    Int position
    Int printed
    Screen<A> screen
    # whether the actions can be listed
    Bool can_list
    # the actions of each place where the game waits, if they can be listed
    ActionGroupCache<Groups, A> candidates
    # otherwise those found where the game waits now, and what finds them
    KnownActions<A> known
    RandomActions<Groups, A> picker
    # all the actions, with the numbers that `play_ui` gives them, if they can be listed
    Vector<A> numbered
```

Plays a game through its interface. A line that starts with # tells what is
wrong.

On the turn of a player it finds the legal actions that no click plays, and when
there is nothing to click at all. It also finds functions of the interface that
change the game.

### Methods of Fuzzer

```rlc
fun prints_clicks() -> Bool
```

Whether to print the commands of `play_ui`.

```rlc
fun say(String command)
```

Prints a command of `play_ui`, when clicks are printed.

```rlc
fun say_move(A action)
```

Prints the command that plays an action, when clicks are printed.

```rlc
fun say_action(A action)
```

Prints an action, when actions are printed.

```rlc
fun report(String problem)
```

Prints a problem and stops the program, which is how libFuzzer learns of it.

```rlc
fun look(G game)
```

Makes the screen that the player of this turn sees, and prints it with
`--fuzz-print=tree`.

```rlc
fun<Any> step(G game, Any validators)
```

Plays one step.

## Functions

```rlc
fun<Playable G, A, Groups, Any> fuzz_ui(
    G game,
    A any,
    Groups groups,
    Any validators,
    Vector<Byte> input,
    Int printed
)
```

Clicks where the bytes of `input` say. The program stops at the first problem. The
clicks it prints can be given to `play_ui`, to see the screen where that happened.
