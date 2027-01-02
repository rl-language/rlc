# enumeration

Listing every value of a type, as all the moves that an action allows.

```rlc
import enumeration
```

It also imports [`collections.vector`](collections/vector.md), [`string`](string.md), [`enum_utils`](enum_utils.md), [`serialization.print`](serialization/print.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/enumeration.rl)

## Enumerable

```rlc
trait<T> Enumerable:
  fun enumerate(T obj, Vector<T> output)
```

A type that lists its own values: `enumerate` appends all of them to
`output`. A Bool appends true and false.

Types that are made only of enumerable ones do not need it. They are listed
by `enumerate(value)`.

**Satisfied by:** [`BInt`](bounded_arg.md#bint), `Bool`, [`LinearlyDistributedInt`](bounded_arg.md#linearlydistributedint), every [`Enum`](enum_utils.md#enum).

## CustomEnumerationError

```rlc
trait<T> CustomEnumerationError:
  fun enumeration_error(T x, String out, Vector<String> context)
```

A type that explains why it cannot be enumerated, or that looks for the
reason in its elements. `context` has the names of the fields that lead to
`x`.

**Satisfied by:** `Byte`, `Float`, `Int`, [`Vector`](collections/vector.md#vector).

## Functions

```rlc
fun enumerate(Bool b, Vector<Bool> output)
```

Appends true and false.

```rlc
fun write_tensor_warning_context(String out, Vector<String> context)
```

Appends to `out` the names of the fields in `context`, separated by dots.

```rlc
fun enumeration_error(Int x, String out, Vector<String> context)
fun enumeration_error(Byte x, String out, Vector<String> context)
fun enumeration_error(Float x, String out, Vector<String> context)
fun<T> enumeration_error(OwningPtr<T> x, String out, Vector<String> context)
fun<T, Int size> enumeration_error(T[size] x, String out, Vector<String> context)
fun<T> enumeration_error(Vector<T> x, String out, Vector<String> context)
```

Appends to `out` why the type has no list of values. Those of an array would
be too many, since they are the combinations of the values of its elements.

```rlc
fun<T> get_enumeration_errors_impl(T obj, String out, Vector<String> context)
```

Appends to `out` what `get_enumeration_errors` returns. `context` has the
names of the fields that lead to `obj`.

```rlc
fun<T> get_enumeration_errors(T obj) -> String
```

Returns the fields of a type that prevent it from being enumerated, and why,
or an empty string if there are none.

```rlc
fun is_surely_enumerable(type T) -> Bool
```

Whether the compiler knows that `get_enumeration_errors` returns an empty string.

```rlc
fun needs_enumeration_check(type T) -> Bool
```

Whether a diagnostic can be produced for T. Used to skip whole field paths.

```rlc
fun<T> can_enumerate(T obj) -> Bool
```

Whether a list can be made. Only undecided cases need to run custom hooks.

```rlc
fun<T> print_enumeration_errors(T obj) -> Bool
```

Prints what `get_enumeration_errors` returns. Returns true if there was
nothing to print.

```rlc
fun<Enum T> enumerate(T b, Vector<T> output)
```

Appends the members of an enum, in order.

```rlc
fun<T> enumerate(T obj) -> Vector<T>
```

Returns every value of the type of `obj`. Those of a type that is not
`Enumerable` are the combinations of the values of its fields, and those of
an alternative are the values of each of its types.

**Example:**

```rl
let choice : BInt<0, 3>
enumerate(choice).size() # 3
```
