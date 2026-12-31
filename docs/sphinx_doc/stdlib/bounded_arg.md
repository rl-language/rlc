# bounded_arg

Integers with bounds. Actions take them as arguments, because all of their
values can be enumerated, and states hold them, because they have a place in
the observation of machine learning.

**Example:**

```rl
act move(BInt<0, 3> x, BInt<0, 3> y)
```

```rlc
import bounded_arg
```

It also imports [`serialization.to_byte_vector`](serialization/to_byte_vector.md), [`string`](string.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/bounded_arg.rl)

## BInt

```rlc
cls<Int min, Int max> BInt:
    Int value
```

An integer from `min` (inclusive) to `max` (exclusive). For example,
`BInt<0, 3>` enumerates 0, 1 and 2. The default observation encodes these
choices as a one-hot vector.

**Satisfies:** [`BoundedInBytes`](serialization/to_byte_vector.md#boundedinbytes), [`ByteVectorParsable`](serialization/to_byte_vector.md#bytevectorparsable), [`ByteVectorSerializable`](serialization/to_byte_vector.md#bytevectorserializable), [`Enumerable`](enumeration.md#enumerable), [`KnowsBounds`](ui/values.md#knowsbounds), [`StringParsable`](string.md#stringparsable), [`StringSerializable`](string.md#stringserializable), [`Tensorable`](observation.md#tensorable).

### Methods of BInt

```rlc
fun init()
```

The value starts from `min`.

```rlc
fun equal(Int other) -> Bool
fun equal(BInt<min, max> other) -> Bool
fun not_equal(Int other) -> Bool
fun not_equal(BInt<min, max> other) -> Bool
fun less(BInt<min, max> other) -> Bool
fun less(Int other) -> Bool
fun greater(BInt<min, max> other) -> Bool
fun greater(Int other) -> Bool
fun greater_equal(BInt<min, max> other) -> Bool
fun greater_equal(Int other) -> Bool
fun less_equal(BInt<min, max> other) -> Bool
fun less_equal(Int other) -> Bool
```

`==`, `!=`, `<`, `<=`, `>` and `>=`, with a number or with another value
of the same type.

```rlc
fun assign(Int other)
```

Takes the value of `other`, or the closest one that is in the bounds.

```rlc
fun add(Int other) -> BInt<min, max>
fun add(BInt<min, max> other) -> BInt<min, max>
fun sub(Int other) -> BInt<min, max>
fun sub(BInt<min, max> other) -> BInt<min, max>
fun mul(Int other) -> BInt<min, max>
fun mul(BInt<min, max> other) -> BInt<min, max>
fun div(Int other) -> BInt<min, max>
fun div(BInt<min, max> other) -> BInt<min, max>
fun reminder(Int other) -> BInt<min, max>
fun reminder(BInt<min, max> other) -> BInt<min, max>
```

`+`, `-`, `*`, `/` and `%`. A result out of the bounds becomes the closest
one that is not.

### Functions on BInt

```rlc
fun<Int min, Int max> max(BInt<min, max> l, BInt<min, max> r) -> BInt<min, max>
```

The larger of two values.

```rlc
fun<Int min, Int max> min(BInt<min, max> l, BInt<min, max> r) -> BInt<min, max>
```

The smaller of two values.

```rlc
fun<Int min, Int max> append_to_vector(BInt<min, max> to_add, Vector<Byte> output)
```

Writes the distance from `min`, in one byte if there are fewer than 256
values and in eight otherwise.

```rlc
fun<Int min, Int max> max_byte_size(BInt<min, max> obj) -> Int
```

```rlc
fun<Int min, Int max> parse_from_vector(
    BInt<min, max> to_add,
    Vector<Byte> output,
    Int index
) -> Bool
```

Reads what `append_to_vector` writes. Any bytes give a value in the bounds,
so the only failure is that there are too few of them.

```rlc
fun<Int min, Int max> append_to_string(BInt<min, max> to_add, String output)
```

Writes the value as an Int.

```rlc
fun<Int min, Int max> parse_string(
    BInt<min, max> to_add,
    String input,
    Int index
) -> Bool
```

Reads an Int. Fails if it is out of the bounds, without changing the value.

```rlc
fun<Int min, Int max> enumerate(BInt<min, max> to_add, Vector<BInt<min, max>> output)
```

Appends every value, from `min` to `max - 1`.

## LinearlyDistributedInt

```rlc
cls<Int min, Int max> LinearlyDistributedInt:
    Int value
```

An integer from `min` (inclusive) to `max` (exclusive), as `BInt`, that is
observed as a single number instead of a one-hot vector: `(value - min -
(max - min) / 2) / (max - min)`, which is -0.5 for `min` and less than 0.5
for all the others.

Use it for quantities, where close numbers mean similar things, and when all
of the values are about as frequent, as health points or a distance. Use
`BInt` for choices.

**Satisfies:** [`BoundedInBytes`](serialization/to_byte_vector.md#boundedinbytes), [`ByteVectorParsable`](serialization/to_byte_vector.md#bytevectorparsable), [`ByteVectorSerializable`](serialization/to_byte_vector.md#bytevectorserializable), [`Enumerable`](enumeration.md#enumerable), [`KnowsBounds`](ui/values.md#knowsbounds), [`StringParsable`](string.md#stringparsable), [`StringSerializable`](string.md#stringserializable), [`Tensorable`](observation.md#tensorable).

### Methods of LinearlyDistributedInt

```rlc
fun init()
```

The value starts from `min`.

```rlc
fun equal(Int other) -> Bool
fun equal(LinearlyDistributedInt<min, max> other) -> Bool
fun not_equal(Int other) -> Bool
fun not_equal(LinearlyDistributedInt<min, max> other) -> Bool
fun less(LinearlyDistributedInt<min, max> other) -> Bool
fun less(Int other) -> Bool
fun greater(LinearlyDistributedInt<min, max> other) -> Bool
fun greater(Int other) -> Bool
fun greater_equal(LinearlyDistributedInt<min, max> other) -> Bool
fun greater_equal(Int other) -> Bool
fun less_equal(LinearlyDistributedInt<min, max> other) -> Bool
fun less_equal(Int other) -> Bool
```

`==`, `!=`, `<`, `<=`, `>` and `>=`, with a number or with another value
of the same type.

```rlc
fun assign(Int other)
```

Takes the value of `other`, or the closest one that is in the bounds.

```rlc
fun add(Int other) -> LinearlyDistributedInt<min, max>
fun add(LinearlyDistributedInt<min, max> other) -> LinearlyDistributedInt<min, max>
fun sub(Int other) -> LinearlyDistributedInt<min, max>
fun sub(LinearlyDistributedInt<min, max> other) -> LinearlyDistributedInt<min, max>
fun mul(Int other) -> LinearlyDistributedInt<min, max>
fun mul(LinearlyDistributedInt<min, max> other) -> LinearlyDistributedInt<min, max>
fun div(Int other) -> LinearlyDistributedInt<min, max>
fun div(LinearlyDistributedInt<min, max> other) -> LinearlyDistributedInt<min, max>
fun reminder(Int other) -> LinearlyDistributedInt<min, max>
fun reminder(LinearlyDistributedInt<min, max> other) -> LinearlyDistributedInt<min, max>
```

`+`, `-`, `*`, `/` and `%`. A result out of the bounds becomes the closest
one that is not.

### Functions on LinearlyDistributedInt

```rlc
fun<Int min, Int max> max(
    LinearlyDistributedInt<min, max> l,
    LinearlyDistributedInt<min, max> r
) -> LinearlyDistributedInt<min, max>
```

The larger of two values.

```rlc
fun<Int min, Int max> min(
    LinearlyDistributedInt<min, max> l,
    LinearlyDistributedInt<min, max> r
) -> LinearlyDistributedInt<min, max>
```

The smaller of two values.

```rlc
fun<Int min, Int max> append_to_vector(
    LinearlyDistributedInt<min, max> to_add,
    Vector<Byte> output
)
```

Writes the distance from `min`, in one byte if there are fewer than 256
values and in eight otherwise.

```rlc
fun<Int min, Int max> max_byte_size(LinearlyDistributedInt<min, max> obj) -> Int
```

```rlc
fun<Int min, Int max> parse_from_vector(
    LinearlyDistributedInt<min, max> to_add,
    Vector<Byte> output,
    Int index
) -> Bool
```

Reads what `append_to_vector` writes. Any bytes give a value in the bounds,
so the only failure is that there are too few of them.

```rlc
fun<Int min, Int max> append_to_string(
    LinearlyDistributedInt<min, max> to_add,
    String output
)
```

Writes the value as an Int.

```rlc
fun<Int min, Int max> parse_string(
    LinearlyDistributedInt<min, max> to_add,
    String input,
    Int index
) -> Bool
```

Reads an Int. Fails if it is out of the bounds, without changing the value.

```rlc
fun<Int min, Int max> enumerate(
    LinearlyDistributedInt<min, max> to_add,
    Vector<LinearlyDistributedInt<min, max>> output
)
```

Appends every value, from `min` to `max - 1`.
