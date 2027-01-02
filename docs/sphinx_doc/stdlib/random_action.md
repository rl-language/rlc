# random_action

Finds legal actions without listing all of them. The fuzz mode `legal`, `rlc-random`
and `--interpret=show` use it.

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

`enumerate_partially` then lists 30 actions `move_to`, one for each unit and all
with the same place, and `complete_action` looks for a place for one of them.

```rlc
import random_action
```

It also imports [`action`](action.md), [`algorithms.equal`](algorithms/equal.md), [`enumeration`](enumeration.md), [`collections.vector`](collections/vector.md), [`serialization.print`](serialization/print.md), [`serialization.to_byte_vector`](serialization/to_byte_vector.md), [`string`](string.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/random_action.rl)

## Constants

```rlc
const COMPLETION_TRIES = 8
```

How many times `complete_action` tries before it gives up.

```rlc
const SAMPLES_OF_ACTION = 32
```

How many times `list_some` looks for the missing arguments of an action.

## FromRandom

```rlc
trait<Arg, G, V> FromRandom:
    fun from_random(V validator, Arg out, Vector<Byte> random, Int index, G game)
```

A validator that can produce an argument of type `Arg` for the actions it is a
condition of. It writes it in `out`, which should be one that it accepts, but can
be any: `can apply` is always asked.

The bytes are read from `index` on, as `parse_choice` does. The same bytes must
always give the same argument, otherwise an input that found a mistake cannot be
played again.

It can read as many bytes as `max_byte_size_of` returns for the argument, such as 8
for an `Int`, and the program stops if it reads more. So `Arg` must have a maximum size:
a `BoundedVector` is fine, and a `Vector` or a `String` is not.

## ValidatedBy

```rlc
trait<S, G, K> ValidatedBy:
    fun validators_of(K action, G game) -> S
```

An action of a game whose validators are of type `S`. `validators_of` returns a
different type for each action, so a template has to look for it in
`AnyGameValidators`, which has all of them.

## PartialChoices

```rlc
cls<A> PartialChoices:
    Vector<A> complete
    Vector<A> incomplete
    # why some of the actions are in neither, as `get_enumeration_errors` says
    String errors
    Bool filled
```

What `enumerate_partially` lists for the actions that can wait together. The ones
with nothing to look for are apart, since `can apply` is enough for them.

### Functions on PartialChoices

```rlc
fun<Groups, A, G, Any> fill_partial_choices(
    PartialChoices<A> choices,
    Groups groups,
    Int wanted,
    G game,
    Any any
)
```

Lists the actions of the group that is at `wanted` in `groups`, which is a
`ResumptionGameAction`.

## RandomActions

```rlc
cls<Groups, A> RandomActions
```

Picks legal actions of a game, listing as few of them as it can. `Groups` is a
`ResumptionGameAction`, and `A` an `AnyGameAction`. The `any` of its functions is an
`AnyGameValidators`.

### Methods of RandomActions

```rlc
fun<G, Any> pick(G game, Any any, Vector<Byte> random, Int index, A chosen) -> Bool
```

Writes in `chosen` a legal action that the bytes pick. Each action counts once,
however many values has an argument that a validator produces. Returns false if
it finds none, which proves that there is none only when `misses_some` is false.

```rlc
fun<G> pick_from_all(G game, Vector<Byte> random, Int index, A chosen) -> Bool
```

The same, but every value of every argument is listed, which can be slow.

```rlc
fun<G, Any> misses_some(G game, Any any) -> Bool
```

Whether `pick` can miss legal actions at this place of the game.

```rlc
fun<G, Any> errors_at(G game, Any any) -> String
```

Why some actions of this place cannot be found, or an empty string.

```rlc
fun<G, Any> list_some(G game, Any any, Int number, Vector<A> out)
```

Appends to `out` the actions of this place that can be listed, legal or not, and
some legal ones of the others: those found by asking the validators
`SAMPLES_OF_ACTION` times. The same `number`, which
is not negative, gives the same ones.

## Functions

```rlc
fun<K, G, Any> is_incomplete(K action, G game, Any any) -> Bool
```

Whether `enumerate_partially` leaves out some arguments of the action. `any` is an
`AnyGameValidators`, here and below, and only its type matters.

```rlc
fun is_surely_partially_enumerable(type A, type G, type Any) -> Bool
```

Whether all the arguments can be listed or supplied by validators
without checking any values at run time.

```rlc
fun<A, G, Any> partial_enumeration_errors(A action, G game, Any any) -> String
```

What `get_enumeration_errors` returns, without the arguments that a validator can
produce. `action` is an `AnyGameAction`.

```rlc
fun<A, G, Any> print_partial_enumeration_errors(A action, G game, Any any) -> Bool
```

Prints what `partial_enumeration_errors` returns. Returns true if there was nothing to
print.

```rlc
fun<K, G, Any> enumerate_partially(K action, G game, Any any, Vector<K> out)
```

Appends to `out` the values of an action, as `enumerate` does, but with a single
one for each argument that a validator can produce: the one it has in `action`.
If there are none, these are all the actions.

```rlc
fun<K, G, Any> can_complete(K action, G game, Any any) -> Bool
```

Whether the validators of the action were built. They are not when a condition
before them is false, and then no value of the missing arguments is legal.

```rlc
fun<K, G, Any> complete_action(
    K action,
    G game,
    Any any,
    Vector<Byte> input,
    Int index
) -> Bool
```

Looks for values of the arguments that `enumerate_partially` left out, with which
`action` can be applied to `game`. Returns false if it does not find them, which
does not mean that there are none.

Each try gives a value to all of them. The first reads them from the bytes, so
that no legal action is out of reach. The others ask the validators, and the bytes
say which one when many produce the same argument.

```rlc
fun<G, A, Groups, Any> random_action(
    G game,
    RandomActions<Groups, A> picker,
    Any any,
    Vector<Byte> random,
    A chosen
) -> Bool
```

Writes in `chosen` a legal action of a game, picked by random bytes. When the
validators do not find any it lists all of them. Returns false if there is none.

```rlc
fun<Groups, A, G, Any> actions_made_of_bytes(
    Groups groups,
    A variant,
    G game,
    Any any
) -> Vector<Vector<A>>
```

Returns, for each group of actions that can wait together, those that cannot be listed
and that a validator can produce. They are what `enumerate_partially` returns.

```rlc
fun<A, G, Any> max_bytes_of_action(A action, G game, Any any) -> Int
```

Returns the most bytes that `make_from_bytes` reads for this kind of action.

```rlc
fun<A, G, Any> can_make_from_bytes(A action, G game, Any any) -> Bool
```

Whether `make_from_bytes` has a validator to ask in this state of the game.

```rlc
fun<A, G, Any> make_from_bytes(A action, G game, Any any, Vector<Byte> input) -> Int
```

Asks the validators, once, for the arguments that `enumerate_partially` left out, and
returns how many bytes they read. The action can be illegal.
