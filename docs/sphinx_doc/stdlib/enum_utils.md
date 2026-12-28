# enum_utils

What all the enums have in common, and loops over their members.

```rlc
import enum_utils
```

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/enum_utils.rl)

## Enum

```rlc
trait<T> Enum:
  fun max(T obj) -> Int
  fun is_enum(T obj) -> Bool
  fun as_int(T obj) -> Int
  fun from_int(T obj, Int new_value)
  fun as_string_literal(T obj) -> StringLiteral
```

Every enum, whose functions the compiler writes. `max` returns the position
of the last member, `as_int` that of the value, and `from_int` changes the
value to the member at a position, which must exist. `as_string_literal`
returns the name of the member.

**Satisfied by:** [`CanvasExport`](ui/interface.md#canvasexport), [`Inherit`](ui/theme.md#inherit), [`Language`](ui/emitter.md#language), [`Palette`](ui/theme.md#palette), [`Weight`](ui/theme.md#weight).

## EnumRange

```rlc
cls<T> EnumRange
```

The members of an enum, as `range` returns them for a loop.

### Methods of EnumRange

```rlc
fun get(Int x) -> T
```

Returns the member at position `x`.

```rlc
fun size() -> Int
```

The number of members.

## Functions

```rlc
fun<Enum T> range(T t) -> EnumRange<T>
```

The members of the enum of `t`, to loop over them.

**Example:**

```rl
let suit : Suit
for current in range(suit):
    print(current)
```
