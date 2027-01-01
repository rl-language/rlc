# ui.play

Plays a game through its interface without a window: what is on the screen, what
can be done, and what a click does. The files `show`, `play_ui` and `fuzz_ui` of
the folder `entry` use it.

```rlc
import ui.play
```

It also imports [`action`](../action.md), [`algorithms.equal`](../algorithms/equal.md), [`algorithms.hash`](../algorithms/hash.md), [`enumeration`](../enumeration.md), [`string`](../string.md), [`random_action`](../random_action.md), [`serialization.print`](../serialization/print.md), [`collections.vector`](../collections/vector.md), [`ui.show`](../ui/show.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/play.rl)

## KnownActions

```rlc
cls<A> KnownActions:
    Vector<A> all
    # whether `all` is only for the place where the game waits
    Bool is_partial
    # why the others cannot be listed, and whether there may be others
    String errors
    Bool misses_some
```

The actions that a game can be asked about. The place of an action in `all` is its
number.

### Functions on KnownActions

```rlc
fun<G, A, Groups, Any> find_actions(
    KnownActions<A> known,
    RandomActions<Groups, A> picker,
    G game,
    Any validators
)
```

Changes `known` to the actions of the place where the game waits. `picker` can be kept for
the next time, so that it does not list the same actions again.

```rlc
fun<A> others_text(KnownActions<A> known) -> String
```

Returns what is said of a list of actions when there may be others.

## SaysWhatNeedsNoClick

```rlc
trait<A> SaysWhatNeedsNoClick:
    fun needs_no_click(A action) -> Bool
```

An action that an interface can leave without a click on purpose, as one that is only
for programs. The interface defines the function:

**Example:**

```rl
fun needs_no_click(AnyGameAction action) -> Bool:
    return action is GameSkipToEnd
```

The game can leave an automated action off the screen. The rule only affects the coverage check.

| Before | After |
| --- | --- |
| ![SaysWhatNeedsNoClick before](../../imgs/ui/reference/SaysWhatNeedsNoClick_before.png) | ![SaysWhatNeedsNoClick after](../../imgs/ui/reference/SaysWhatNeedsNoClick_after.png) |

## HasPlayers

```rlc
trait<G> HasPlayers:
    fun get_current_player(G game) -> Int
```

A game that says whose turn it is. Without it there is only the player 0.

## Functions

```rlc
fun<A> every_action(A any) -> Vector<A>
```

Returns the actions of a game with all of their arguments, or none when they are
too many to list, as with an argument that is an `Int`.

```rlc
fun<G, A, Groups, Any> known_actions(
    G game,
    A any,
    Groups groups,
    Any validators
) -> KnownActions<A>
```

Returns the actions of a game with all of their arguments. When they are too many to
list, as with an argument that is an `Int`, it returns those of the place where the game
waits: all of the ones that can be listed, and some of the others, if a validator
has `from_random` for them.

```rlc
fun<G, A> can_play(A action, G game) -> Bool
```

Whether an action is legal now.

```rlc
fun<G, A> play_action(A action, G game)
```

Plays an action.

```rlc
fun<A> clickable_targets(Screen<A> screen) -> Vector<Int>
```

The positions of the targets that a player can click.

```rlc
fun<A> is_offered(Screen<A> screen, Vector<Int> clickable, A action) -> Bool
```

Whether one of some targets plays an action.

```rlc
fun<A> can_select(
    Screen<A> screen,
    Vector<Int> clickable,
    StringLiteral name,
    Int value
) -> Bool
```

Whether a click on some target selects a value.

```rlc
fun<A> is_offered_after_selecting(
    Screen<A> screen,
    Vector<Int> clickable,
    A action
) -> Bool
```

Whether an action is played by a click after another one that selects something, as
when a player selects a unit and then the square where it goes.

```rlc
fun<A> matches(
    Screen<A> screen,
    Vector<Int> clickable,
    ClickAfterSelecting click,
    ActionNumbers numbers
) -> Bool
```

```rlc
fun<A> is_left_out(A action) -> Bool
```

Whether the interface leaves an action without a click on purpose.

```rlc
fun<G, A> actions_without_click(
    Screen<A> screen,
    G game,
    Vector<A> moves,
    Vector<Int> legal
) -> Vector<Int>
```

Returns the positions in `moves` of the legal actions that no click plays, whatever is
selected, without those that need none. `legal` are the positions of those that are legal. The screen must have been
shown with `finds_after_selecting`.

```rlc
fun<G, A> remove_offered_later(
    Screen<A> screen,
    G game,
    Vector<A> moves,
    Vector<Int> clickable,
    Vector<Int> missing
)
```

Removes the actions that a click plays after one that selects something, by showing the
game again with each thing that can be selected. This is only needed when more than the
arguments of the clicks depends on what is selected.

```rlc
fun<G, A> legal_positions(Vector<A> moves, G game) -> Vector<Int>
```

The positions in `moves` of the actions that are legal.

```rlc
fun<G> player_of(G game) -> Int
```

The number of the action of a player, or -1 for chance.

```rlc
fun<G, A> legal_actions_text(G game, KnownActions<A> known) -> String
```

Returns the legal actions on the turn of chance, which nobody clicks.

```rlc
fun<G, A> screen_text(Screen<A> screen, G game, KnownActions<A> known) -> String
```

Returns the text of the screen, with the legal actions that no click plays.

```rlc
fun<G, A> click_target(Screen<A> screen, G game, Int position)
```

Does what a click on a target does.
