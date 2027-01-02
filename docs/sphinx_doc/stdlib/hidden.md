# hidden

Values that players and networks do not see.

```rlc
import hidden
```

It also imports [`collections.vector`](collections/vector.md), [`serialization.to_byte_vector`](serialization/to_byte_vector.md), [`string`](string.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/hidden.rl)

## Hidden

```rlc
cls<T> Hidden:
    T value
```

A value that machine learning does not observe, whoever the player is. The
deck of a card game is one: no player knows its order.

**Satisfies:** [`BoundedInBytes`](serialization/to_byte_vector.md#boundedinbytes), [`ByteVectorParsable`](serialization/to_byte_vector.md#bytevectorparsable), [`ByteVectorSerializable`](serialization/to_byte_vector.md#bytevectorserializable), [`StringParsable`](string.md#stringparsable), [`StringSerializable`](string.md#stringserializable), [`Tensorable`](observation.md#tensorable).

### Methods of Hidden

```rlc
fun assign(T content)
```

Changes the value.

```rlc
fun append_to_vector(Vector<Byte> output)
```

Writes the value. It is hidden only from observations.

```rlc
fun max_byte_size() -> Int
```

```rlc
fun parse_from_vector(Vector<Byte> output, Int index) -> Bool
```

Reads the value.

```rlc
fun append_to_string(String output)
```

Writes the value. It is hidden only from observations.

```rlc
fun parse_string(String input, Int index) -> Bool
```

Reads the value.

## HiddenInformation

```rlc
cls<T> HiddenInformation:
    T value
    Int owner
```

A value that only the player `owner` observes, as the cards in a hand, or
that everyone does if `owner` is -1.

**Satisfies:** [`Tensorable`](observation.md#tensorable).

### Methods of HiddenInformation

```rlc
fun assign(T content)
```

Changes the value.

```rlc
fun is_visible_to_all() -> Bool
```

Whether every player observes the value.

```rlc
fun set_visible_by_all()
```

Shows the value to every player.

```rlc
fun set_visible_by_player(Int player_id)
```

Shows the value only to a player.
