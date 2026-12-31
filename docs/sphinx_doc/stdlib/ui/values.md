# ui.values

The values that a type of the game can have, as an interface shows them and
gives them to actions.

```rlc
import ui.values
```

It also imports [`string`](../string.md), [`bounded_arg`](../bounded_arg.md), [`enumeration`](../enumeration.md), [`enum_utils`](../enum_utils.md), [`collections.vector`](../collections/vector.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/values.rl)

## FieldPaths

```rlc
cls<Paths...> FieldPaths:
    Paths paths...
```

## ValueRange

```rlc
cls ValueRange:
    Bool bounded
    Int low
    Int high
    Vector<String> names
```

The numbers that stand for the values of a type: those of a `BInt`, the
positions of the members of an enum, 0 and 1 for a `Bool`. They go from
`low` to `high` excluded, and `names` has the names of the values, in order.
A type that is not `bounded` has too many values, and no names.

## ValueBounds

```rlc
cls ValueBounds:
    Bool bounded
    Int low
    Int high
```

The first number that a value can be, and the one after the last. It is not
`bounded` when it can be any number.

## KnowsBounds

```rlc
trait<T> KnowsBounds:
    fun known_bounds(T value) -> ValueBounds
```

A number that knows its bounds, as `BInt`.

**Satisfied by:** [`BInt`](../bounded_arg.md#bint), [`LinearlyDistributedInt`](../bounded_arg.md#linearlydistributedint).

## HeldTypes

```rlc
cls<Types...> HeldTypes:
    Types types...
```

One field for each type that a variable such as `Unit | Door` can hold.

## Functions

```rlc
fun paths_type(type C) -> type
```

```rlc
fun<V> enum_names(V value) -> Vector<String>
```

Returns the names of the members of an enum, in order, and none for other
types.

```rlc
fun<T> is_bounded_number(T value) -> Bool
```

Whether the type is a number that lists its values, as a `BInt`: an
`Enumerable` class with a single field, `Int value`.

```rlc
fun same_text(StringLiteral a, StringLiteral b) -> Bool
```

Whether two texts are the same.

```rlc
fun<T> only_has_value(T value) -> Bool
```

Whether `Int value` is the only field of a class.

```rlc
fun<T> number_in(T value) -> Int
```

Returns the number in a value of a type that `is_bounded_number` accepts.

```rlc
fun<Int Low, Int High> known_bounds(BInt<Low, High> value) -> ValueBounds
fun<Int Low, Int High> known_bounds(
    LinearlyDistributedInt<Low, High> value
) -> ValueBounds
```

```rlc
fun<T> value_bounds(T value) -> ValueBounds
```

Returns the numbers that a value can be, without their names as in `value_range`,
which takes a lot longer.

```rlc
fun<T> value_range(T value) -> ValueRange
```

Returns the values that a type can have. Without `Enumerable` it has no
range.

```rlc
fun<P> field_key(P path) -> String
```

```rlc
fun<T> number_fields(T element) -> Vector<String>
```

Store the complete reflected path of each numeric field for Get. The
collection stack may hold elements of different types at every depth.

```rlc
fun held_types(type T) -> type
```

```rlc
fun<T> is_pixel(T value) -> Bool
```

Whether `value` has the fields `x` and `y`, which are numbers.

```rlc
fun<R, Q> has_field(R value, Q selector) -> Bool
```

Whether a selector is one of the fields of the given value.
