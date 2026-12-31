# serialization.to_byte_vector

How values are written as bytes and read back. States are saved, and actions
sent, this way.

```rlc
import serialization.to_byte_vector
```

It also imports [`collections.vector`](../collections/vector.md), [`enum_utils`](../enum_utils.md), [`string`](../string.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/serialization/to_byte_vector.rl)

## ByteVectorSerializable

```rlc
trait<T> ByteVectorSerializable:
    fun append_to_vector(T to_add, Vector<Byte> output)
```

A type that chooses how it is written as bytes. The others are written
through their fields.

**Satisfied by:** [`BInt`](../bounded_arg.md#bint), `Bool`, `Byte`, [`Dict`](../collections/dictionary.md#dict), `Float`, [`Hidden`](../hidden.md#hidden-1), `Int`, [`LinearlyDistributedInt`](../bounded_arg.md#linearlydistributedint), [`Vector`](../collections/vector.md#vector), every [`Enum`](../enum_utils.md#enum).

## ByteVectorParsable

```rlc
trait<T> ByteVectorParsable:
    fun parse_from_vector(T result, Vector<Byte> input, Int index) -> Bool
```

A type that chooses how it is read from bytes. One that implements
`ByteVectorSerializable` must implement it too, to be read back.

`parse_from_vector` reads from the byte at `index` on and moves `index`
after what it read. It returns false if that is not possible.

**Satisfied by:** [`BInt`](../bounded_arg.md#bint), `Bool`, [`BoundedVector`](../collections/vector.md#boundedvector), `Byte`, [`Dict`](../collections/dictionary.md#dict), `Float`, [`Hidden`](../hidden.md#hidden-1), `Int`, [`LinearlyDistributedInt`](../bounded_arg.md#linearlydistributedint), [`String`](../string.md#string-1), [`Vector`](../collections/vector.md#vector), every [`Enum`](../enum_utils.md#enum).

## BoundedInBytes

```rlc
trait<T> BoundedInBytes:
    fun max_byte_size(T obj) -> Int
```

A type that says how many bytes `as_byte_vector` can return for it. One that implements
`ByteVectorSerializable` must implement it too, or it counts as one without a maximum.

**Satisfied by:** [`BInt`](../bounded_arg.md#bint), `Bool`, [`BoundedVector`](../collections/vector.md#boundedvector), `Byte`, `Float`, [`Hidden`](../hidden.md#hidden-1), `Int`, [`LinearlyDistributedInt`](../bounded_arg.md#linearlydistributedint), every [`Enum`](../enum_utils.md#enum).

## Functions

```rlc
fun append_to_vector(Int to_add, Vector<Byte> output)
fun append_to_vector(Float to_add, Vector<Byte> output)
```

Appends the eight bytes of the number.

```rlc
fun append_to_vector(Bool to_add, Vector<Byte> output)
fun append_to_vector(Byte to_add, Vector<Byte> output)
```

Appends one byte.

```rlc
fun<Enum T> append_to_vector(T to_add, Vector<Byte> output)
```

Appends the position of the member, in one byte if there are at most 256
members and in eight otherwise.

```rlc
fun<T> append_to_vector(Vector<T> to_add, Vector<Byte> output)
```

Appends the number of elements, as an Int, and then the elements.

```rlc
fun<T, Int X> append_to_vector(T[X] to_add, Vector<Byte> output)
```

Appends the elements.

```rlc
fun<T> append_to_byte_vector(T to_convert, Vector<Byte> out)
```

Appends to `out` what `as_byte_vector` returns.

```rlc
fun<T> as_byte_vector(T to_convert) -> Vector<Byte>
```

Returns a value of any type as bytes, which `from_byte_vector` can read. An
alternative is the position of its type, as for an enum, and then the value.

```rlc
fun wrapped(Int value, Int size) -> Int
```

The remainder of `value` divided by `size`, which is never negative.

```rlc
fun parse_from_vector(Int result, Vector<Byte> input, Int index) -> Bool
fun parse_from_vector(Float result, Vector<Byte> input, Int index) -> Bool
```

Reads eight bytes.

```rlc
fun parse_from_vector(Bool result, Vector<Byte> input, Int index) -> Bool
```

Reads one byte, which is false if it is zero and true otherwise.

```rlc
fun parse_from_vector(Byte result, Vector<Byte> input, Int index) -> Bool
```

Reads one byte.

```rlc
fun<T> parse_from_vector(Vector<T> output, Vector<Byte> input, Int index) -> Bool
```

Reads the elements, in place of those that the vector has.

```rlc
fun<T, Int max_size> parse_from_vector(
    BoundedVector<T, max_size> output,
    Vector<Byte> input,
    Int index
) -> Bool
```

Reads the elements. Fails if there are more than `max_size`.

```rlc
fun parse_from_vector(String output, Vector<Byte> input, Int index) -> Bool
```

Reads a string. Fails if the null terminator is missing.

```rlc
fun<Enum X> parse_from_vector(X to_add, Vector<Byte> input, Int index) -> Bool
```

Reads a member of an enum. Any number gives one.

```rlc
fun<T, Int X> parse_from_vector(T[X] to_add, Vector<Byte> input, Int index) -> Bool
```

Reads as many elements as the array has.

```rlc
fun<T> from_byte_vector(T result, Vector<Byte> input) -> Bool
```

Reads `result` from the bytes that `as_byte_vector` returns. Returns false
if that is not possible.

```rlc
fun<T> from_byte_vector(T result, Vector<Byte> input, Int read_bytes) -> Bool
```

The same, from the byte at `read_bytes` on. `read_bytes` is moved after what
is read.

```rlc
fun max_byte_size(Int obj) -> Int
fun max_byte_size(Float obj) -> Int
fun max_byte_size(Bool obj) -> Int
fun max_byte_size(Byte obj) -> Int
fun<Enum T> max_byte_size(T obj) -> Int
```

```rlc
fun<T, Int max_size> max_byte_size(BoundedVector<T, max_size> obj) -> Int
fun<T, Int X> max_byte_size(T[X] obj) -> Int
```

The same as an Int for the number of elements, and as many elements as it can have.

```rlc
fun<T> max_byte_size_of(T obj) -> Int
```

Returns the most bytes that `as_byte_vector` returns for a value of this type, or -1 if
there is no maximum, as with a `Vector` or a `String`. Only the type of `obj` matters.
