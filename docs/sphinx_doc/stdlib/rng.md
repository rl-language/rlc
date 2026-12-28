# rng

Random numbers.

```rlc
import rng
```

It also imports [`collections.vector`](collections/vector.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/rng.rl)

## RNG

```rlc
cls RNG:
    Int[4] s
```

A generator of random numbers. The same seed always gives the same numbers,
so a game that holds one can be replayed. Call `set_seed` before using it.

**Satisfies:** [`Tensorable`](observation.md#tensorable).

### Methods of RNG

```rlc
fun randint(Int min, Int max) -> Int
```

Returns a number from `min` (inclusive) to `max` (exclusive), all with the
same probability.

```rlc
fun set_seed(Int new_seed)
```

Starts again from a seed.

```rlc
fun next() -> Int
```

Returns the next 64 random bits, which can be a negative number.

### Functions on RNG

```rlc
fun size_as_observation_tensor(RNG obj) -> Int
```

Generators are not observed.

```rlc
fun write_in_observation_tensor(
    RNG obj,
    Int observer_id,
    Vector<Float> output,
    Int counter
)
```

Writes nothing: knowing the generator would be knowing the future.

## configure_rng

```rlc
act configure_rng() -> ConfigureRNG:
    act set_rng_bit(Bool bit)
```

Chooses the seed of a generator with 64 actions, one for each bit, so that
chance is a part of the actions of the game. `rng` is the generator once it
is done.

**Satisfies:** [`Playable`](entry/fuzzing.md#playable), [`Tensorable`](observation.md#tensorable).

### Functions on ConfigureRNG

```rlc
fun size_as_observation_tensor(ConfigureRNG obj) -> Int
```

It is not observed.

```rlc
fun write_in_observation_tensor(
    ConfigureRNG obj,
    Int observer_id,
    Vector<Float> output,
    Int counter
)
```

Writes nothing.

## Functions

```rlc
fun make_rng(Int seed) -> RNG
```

Returns a generator that starts from a seed.
