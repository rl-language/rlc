# entry.fuzzing

What the fuzz modes of `rlc` share, which are the files `entry/fuzz_*.rl`.

A mode plays a game as the bytes of libFuzzer say, until something goes wrong. A
program can declare `check` to say what must be true during the whole game:

**Example:**

```rl
fun check(Game game):
    assert(game.hits <= game.shots, "more hits than shots")
```

```rlc
import entry.fuzzing
```

It also imports [`random_action`](../random_action.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/fuzzing.rl)

## Constants

```rlc
const PRINT_NOTHING = 0
```

What a mode prints of its steps, as `--fuzz-print` says.

```rlc
const PRINT_ACTIONS = 1
const PRINT_CLICKS = 2
const PRINT_TREE = 3
```

## Playable

```rlc
trait<G> Playable:
    fun is_done(G game) -> Bool
```

A game that says when it is over, as every action does.

**Satisfied by:** [`ConfigureRNG`](../rng.md#configure_rng).

## Checked

```rlc
trait<G> Checked:
    fun check(G game)
```

A game with a `check`, which stops the program when something is wrong. The fuzz
modes call it at the start and after each action.

## Functions

```rlc
fun<G> check_game(G game)
```

Calls the `check` of a game, if it has one.

```rlc
fun<A, G, Any> check_actions_can_be_found(A any, G game, Any validators)
```

Stops the program when an argument of an action has no list of values, and no validator
with a `from_random` that produces it, since the action would never be played.
