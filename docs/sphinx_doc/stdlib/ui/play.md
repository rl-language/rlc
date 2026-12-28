# ui.play

Plays a game through its interface without a window: what is on the screen, what
can be done, and a player that tries things at random. `ui/screen_entry.rl` uses
it.

```rlc
import ui.play
```

It also imports [`action`](../action.md), [`algorithms.equal`](../algorithms/equal.md), [`algorithms.hash`](../algorithms/hash.md), [`enumeration`](../enumeration.md), [`rng`](../rng.md), [`string`](../string.md), [`serialization.print`](../serialization/print.md), [`collections.vector`](../collections/vector.md), [`ui.show`](../ui/show.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/play.rl)

## HasPlayers

```rlc
trait<G> HasPlayers:
    fun get_current_player(G game) -> Int
```

A game that says whose turn it is. Without it there is only the player 0.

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
    RNG random
    Screen<A> screen
    Vector<A> moves
    Vector<SeenTarget> seen
    Vector<String> problems
```

Plays at random for some steps, and prints each as a command of `play_ui` before
doing it. Lines that start with # tell what is wrong. `start` is a new game.

On the turn of a player it finds the legal actions that no click plays, and when
there is nothing to click at all. It also finds functions of the interface that
change the game.

### Methods of Fuzzer

```rlc
fun report(String problem)
```

Prints a problem, once.

```rlc
fun remember_targets()
```

Remembers which targets were there, and which were legal.

```rlc
fun step(G game) -> Bool
```

Plays one step. Returns false when nothing can be done.

```rlc
fun finish(Int steps) -> Int
```

Prints what to look at after playing. Returns how many problems there were.

## Functions

```rlc
fun<A> every_action(A any) -> Vector<A>
```

Returns the actions of a game with all of their arguments, or none when they are
too many to list, as with an argument that is an `Int`.

```rlc
fun<G, A> can_play(A action, G game) -> Bool
```

Whether an action is legal now.

```rlc
fun<G, A> play_action(A action, G game)
```

Plays an action.

```rlc
fun<A> is_offered(Screen<A> screen, A action) -> Bool
```

Whether one of the targets of a screen plays an action.

```rlc
fun<A> remove_offered(Screen<A> screen, Vector<A> moves, Vector<Int> positions)
```

Removes the actions that a click on the screen plays.

```rlc
fun<G, A> actions_without_click(
    Screen<A> screen,
    G game,
    Vector<A> moves
) -> Vector<Int>
```

Returns the positions in `actions` of those that are legal and that no click
plays, whatever is selected. It tries each selection that a click can make.

```rlc
fun<G> player_of(G game) -> Int
```

The number of the action of a player, or -1 for chance.

```rlc
fun<G, A> legal_actions_text(G game, Vector<A> moves) -> String
```

Returns the legal actions on the turn of chance, which nobody clicks.

```rlc
fun<G, A> screen_text(Screen<A> screen, G game, Vector<A> moves) -> String
```

Returns the text of the screen, with the legal actions that no click plays.

```rlc
fun<G, A> click_target(Screen<A> screen, G game, Int position)
```

Does what a click on a target does.
