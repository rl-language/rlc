# entry.choices

What the fuzz modes of `rlc` share, which are the files `entry/fuzz_*.rl`.

A mode plays a game until something goes wrong. It asks a `Choices` what to do
each time, which follows either the input of libFuzzer or a seed. A program can
declare `check` to say what must be true during the whole game:

**Example:**

```rl
fun check(Game game):
    assert(game.hits <= game.shots, "more hits than shots")
```

```rlc
import entry.choices
```

It also imports [`action`](../action.md), [`collections.vector`](../collections/vector.md), [`rng`](../rng.md), [`serialization.print`](../serialization/print.md), [`string`](../string.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/choices.rl)

## Constants

```rlc
const PRINT_NOTHING = 0
```

What a fuzzer prints of its steps, as `--fuzz-print` says.

```rlc
const PRINT_ACTIONS = 1
const PRINT_CLICKS = 2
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

## Choices

```rlc
cls Choices
```

What a fuzzer does next. libFuzzer gives an input and learns which inputs reach
new code. Without it, as in the interpreter, the choices are random.

### Methods of Choices

```rlc
fun read(Vector<Byte> input)
```

Follows an input. The same input always makes the same choices.

```rlc
fun randomize(Int seed, Int steps)
```

Chooses at random for some steps. The same seed always makes the same
choices.

```rlc
fun print_steps(Int printed)
```

Says what to print of each step, with one of the constants above.

```rlc
fun prints_actions() -> Bool
```

Whether to print each action that is played.

```rlc
fun prints_clicks() -> Bool
```

Whether to print what is clicked, as commands of `play_ui`.

```rlc
fun remark(String text)
```

Prints a remark between the steps, unless nothing is printed.

```rlc
fun has_input() -> Bool
```

Whether the choices come from an input. A mode must then play one game only,
and stop the program when it finds a problem.

```rlc
fun next() -> Bool
```

Whether there is something else to do. Call it once before each step.

```rlc
fun next_byte() -> Byte
```

Returns the next byte, or 0 when the input is over.

```rlc
fun choose(Int count) -> Int { count > 0 }
```

Returns a number from 0 to `count - 1`. It takes only the bytes that it
needs, so that each byte of an input matters.

```rlc
fun<A> read_action(A action) -> Bool
```

Replaces `action` with the one that the next bytes spell. Returns false when the
input is over.

## Functions

```rlc
fun<G> check_game(G game)
```

Calls the `check` of a game, if it has one.
