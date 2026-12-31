# entry.fuzzer_choices

How a fuzz mode finds a legal action without listing all of them.

`enumerate` combines all the values of all the arguments of an action, which are
many when one is a place on a board. A validator of the action can help: if the
game says how to turn random bytes into an argument that it accepts, with a
function `from_random`, the values of that argument are not listed.

**Example:**

```rl
act move_to(BInt<0, 30> unit, Place place) {reach_of(board, unit)}

fun from_random(Reach reach, Place out, Vector<Byte> random, Int index, Game game):
    out.x = reach.x + parse_choice(reach.size, random, index)
```

`fuzzer_enumerate` then lists 30 actions `move_to`, one for each unit and all
with the same place, and `fuzzer_complete` looks for a place for one of them.

```rlc
import entry.fuzzer_choices
```

It also imports [`action`](../action.md), [`enumeration`](../enumeration.md), [`collections.vector`](../collections/vector.md), [`serialization.to_byte_vector`](../serialization/to_byte_vector.md), [`string`](../string.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/fuzzer_choices.rl)

## Constants

```rlc
const FUZZER_TRIES = 8
```

How many times `fuzzer_complete` tries before it gives up.

## FromRandom

```rlc
trait<Arg, G, V> FromRandom:
    fun from_random(V validator, Arg out, Vector<Byte> random, Int index, G game)
```

A validator that can produce an argument of type `Arg` for the actions it is a
condition of. It writes it in `out`, which should be one that it accepts, but can
be any: the fuzzer always asks `can apply`.

The bytes are read from `index` on, as `parse_choice` does. The same bytes must
always give the same argument, otherwise an input that found a mistake cannot be
played again.

## ValidatedBy

```rlc
trait<S, G, K> ValidatedBy:
    fun validators_of(K action, G game) -> S
```

An action of a game whose validators are of type `S`. `validators_of` returns a
different type for each action, so a template has to look for it in
`AnyGameValidators`, which has all of them.

## FuzzerChoices

```rlc
cls<A> FuzzerChoices:
    Vector<A> complete
    Vector<A> incomplete
    Bool filled
```

What `fuzzer_enumerate` lists for the actions that can wait together. The ones
with nothing to look for are apart, since `can apply` is enough for them.

### Functions on FuzzerChoices

```rlc
fun<Groups, A, G, Any> fill_fuzzer_choices(
    FuzzerChoices<A> choices,
    Groups groups,
    Int wanted,
    G game,
    Any any
)
```

Lists the actions of the group that is at `wanted` in `groups`, which is a
`ResumptionGameAction`.

## Functions

```rlc
fun<K, G, Any> fuzzer_is_incomplete(K action, G game, Any any) -> Bool
```

Whether `fuzzer_enumerate` leaves out some arguments of the action. `any` is an
`AnyGameValidators`, here and below, and only its type matters.

```rlc
fun<A, G, Any> fuzzer_enumeration_errors(A action, G game, Any any) -> String
```

What `get_enumeration_errors` returns, without the arguments that a validator can
produce. `action` is an `AnyGameAction`.

```rlc
fun<K, G, Any> fuzzer_enumerate(K action, G game, Any any, Vector<K> out)
```

Appends to `out` the values of an action, as `enumerate` does, but with a single
one for each argument that a validator can produce: the one it has in `action`.
If there are none, these are all the actions.

```rlc
fun<K, G, Any> fuzzer_can_complete(K action, G game, Any any) -> Bool
```

Whether the validators of the action were built. They are not when a condition
before them is false, and then no value of the missing arguments is legal.

```rlc
fun<K, G, Any> fuzzer_complete(
    K action,
    G game,
    Any any,
    Vector<Byte> input,
    Int index
) -> Bool
```

Looks for values of the arguments that `fuzzer_enumerate` left out, with which
`action` can be applied to `game`. Returns false if it does not find them, which
does not mean that there are none.

Each try gives a value to all of them. The first reads them from the bytes, so
that no legal action is out of reach. The others ask the validators, and the bytes
say which one when many produce the same argument.
