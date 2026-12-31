# collections.vector

Sequences of elements whose size can change.

```rlc
import collections.vector
```

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/collections/vector.rl)

## Vector

```rlc
cls<T> Vector
```

Stores elements contiguously, as the vector of C++. Operations that
reallocate storage invalidate references to its elements. Retrieve an
element again after changing the vector.

**Satisfies:** [`ByteVectorParsable`](../serialization/to_byte_vector.md#bytevectorparsable), [`ByteVectorSerializable`](../serialization/to_byte_vector.md#bytevectorserializable), [`CustomEnumerationError`](../enumeration.md#customenumerationerror), [`CustomEqual`](../algorithms/equal.md#customequal), [`CustomTensorWarnings`](../observation.md#customtensorwarnings), [`Hashable`](../algorithms/hash.md#hashable), [`Listed`](../ui/show.md#listed), [`StringParsable`](../string.md#stringparsable), [`StringSerializable`](../string.md#stringserializable), [`Tensorable`](../observation.md#tensorable).

### Methods of Vector

```rlc
fun init()
```

A vector starts empty, and allocates no memory until it has elements.

```rlc
fun drop()
```

Destroys the elements and releases their memory.

```rlc
fun assign(Vector<T> other)
```

Copies the elements of `other`.

```rlc
fun resize(Int new_size)
```

Changes how many elements there are. The last ones are removed, or
default ones are added.

```rlc
fun back() -> ref T
```

Returns a reference to the last element. The vector must not be empty.

```rlc
fun get(Int index) -> ref T
```

Returns a reference to the element at `index`.

```rlc
fun set(Int index, T value)
```

Assigns `value` to the element at `index`.

```rlc
fun append(T value)
```

Appends an element.

```rlc
fun reserve_more(Int quantity)
```

Allocates the memory for `quantity` more elements, so that appending
them does not move the others.

```rlc
fun append_all(Vector<T> other)
```

Appends every element of `other`, which can be this vector.

```rlc
fun empty() -> Bool
```

Whether there are no elements.

```rlc
fun clear()
```

Removes all the elements.

```rlc
fun pop() -> T
```

Removes the last element and returns it. The vector must not be empty.

```rlc
fun drop_back(Int quantity)
```

Removes the last `quantity` elements.

```rlc
fun erase(Int index)
```

Removes the element at `index`, and moves back those that follow.

```rlc
fun size() -> Int
```

The number of elements.

## BoundedVector

```rlc
cls<T, Int max_size> BoundedVector
```

A vector that never has more than `max_size` elements.

Machine learning can observe it, since the room it takes is known: that of
`max_size` elements, however many there are.

**Satisfies:** [`BoundedInBytes`](../serialization/to_byte_vector.md#boundedinbytes), [`ByteVectorParsable`](../serialization/to_byte_vector.md#bytevectorparsable), [`CustomTensorWarnings`](../observation.md#customtensorwarnings), [`Listed`](../ui/show.md#listed), [`StringParsable`](../string.md#stringparsable), [`StringSerializable`](../string.md#stringserializable), [`Tensorable`](../observation.md#tensorable).

### Methods of BoundedVector

```rlc
fun assign(BoundedVector<T, max_size> other)
```

Copies the elements of `other`.

```rlc
fun resize(Int new_size)
```

Changes how many elements there are, up to `max_size`.

```rlc
fun max_size() -> Int
```

The largest number of elements.

```rlc
fun back() -> ref T
fun get(Int index) -> ref T
fun set(Int index, T value)
```

As in `Vector`.

```rlc
fun append(T value) -> Bool
```

Appends an element and returns true, or does nothing and returns false if
there are already `max_size`.

```rlc
fun empty() -> Bool
fun clear()
fun pop() -> T
fun drop_back(Int quantity)
fun erase(Int index)
```

As in `Vector`.

```rlc
fun size() -> Int
```

The number of elements.

## Functions

```rlc
fun<T, Int N> to_vector(T[N] values) -> Vector<T>
```

Returns a vector with a copy of each element of an array, as in
`to_vector([1, 2, 3])`.
