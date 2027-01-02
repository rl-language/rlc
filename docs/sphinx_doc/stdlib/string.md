# string

Strings, and how values are written as text and read back.

**Example:**

```rl
let text = to_string(value)
from_string(other, text) # other is now the same as value
```

```rlc
import string
```

It also imports [`collections.vector`](collections/vector.md), [`enum_utils`](enum_utils.md), [`serialization.to_byte_vector`](serialization/to_byte_vector.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/string.rl)

## String

```rlc
cls String
```

A sequence of characters terminated by a zero byte. A change to the string
can reallocate its storage and invalidate references to its characters.

**Satisfies:** [`ByteVectorParsable`](serialization/to_byte_vector.md#bytevectorparsable), [`Formattable`](#formattable), [`Hashable`](algorithms/hash.md#hashable), [`StringParsable`](#stringparsable), [`StringSerializable`](#stringserializable).

### Methods of String

```rlc
fun init()
```

A string starts empty.

```rlc
fun append(Byte b)
```

Appends a character.

```rlc
fun get(Int index) -> ref Byte
```

Returns a reference to the character at `index`.

```rlc
fun substring_matches(StringLiteral lit, Int pos) -> Bool
```

Whether the characters from `pos` on are those of `lit`.

```rlc
fun size() -> Int
```

The number of characters, without the null terminator.

```rlc
fun count(Byte b) -> Int
```

How many times a character appears.

```rlc
fun append(StringLiteral str)
fun append(String str)
```

Appends another string.

```rlc
fun append_quoted(String str)
```

Appends `str` between double quotes, with a backslash before the quotes
and the backslashes it contains.

```rlc
fun add(String other) -> String
fun add(StringLiteral other) -> String
```

`+`. Returns the two strings one after the other, without changing them.

```rlc
fun equal(StringLiteral other) -> Bool
fun equal(String other) -> Bool
```

Whether the two strings have the same characters.

```rlc
fun not_equal(String other) -> Bool
fun not_equal(StringLiteral other) -> Bool
```

Whether the two strings differ.

```rlc
fun drop_back(Int quantity)
```

Removes the last `quantity` characters.

```rlc
fun back() -> ref Byte
```

Returns a reference to the last character.

```rlc
fun reverse()
```

Reverses the string in place.

```rlc
fun to_indented_lines() -> String
```

Returns the string with a new line after each open parenthesis and
comma, and before each closed parenthesis, indented by how many
parentheses are open. What is between double quotes does not change.

```rlc
fun append_to_string(String output)
```

Appends the string between quotes, as `append_quoted` does.

```rlc
fun append_formatted(String output)
```

Strings are inserted in format strings as they are, without quotes.

```rlc
fun parse_string(String buffer, Int index) -> Bool
```

Reads a string between quotes, as `append_quoted` writes it.

```rlc
fun compute_hash() -> Int
```

Considers every character.

```rlc
fun parse_from_vector(Vector<Byte> input, Int index) -> Bool
```

Reads a string. Fails if the null terminator is missing.

### Functions on String

```rlc
ext fun load_file(String file_name, String out) -> Bool
```

Reads the file at the path `file_name` into `out`, in place of what it had.
Returns false, without changing `out`, if the file cannot be opened.

```rlc
ext fun read_line(String out) -> Bool
```

Replaces `out` with the next line that the user writes, without its end.
Returns false when there are no more, and leaves `out` empty.

```rlc
fun drop_trailing_newline(String output)
```

Removes the last character of `output` if it is a newline. Format strings
call it once they are built.

## StringSerializable

```rlc
trait<T> StringSerializable:
    fun append_to_string(T to_add, String output)
```

A type that chooses how it is written as text. The others are written
through their fields, as `{x: 1, y: 2}`.

**Satisfied by:** [`BInt`](bounded_arg.md#bint), `Bool`, [`BoundedVector`](collections/vector.md#boundedvector), `Byte`, [`Dict`](collections/dictionary.md#dict), `Float`, [`Hidden`](hidden.md#hidden-1), `Int`, [`LinearlyDistributedInt`](bounded_arg.md#linearlydistributedint), [`String`](#string-1), `StringLiteral`, [`Vector`](collections/vector.md#vector), every [`Enum`](enum_utils.md#enum).

## CustomGetTypeName

```rlc
trait<T> CustomGetTypeName:
    fun get_type_name(T to_add) -> StringLiteral
```

A type that chooses the name that is written before it in an alternative.

## Formattable

```rlc
trait<T> Formattable:
    fun append_formatted(T value, String output)
```

Trait that a type can implement to choose the text that format strings
insert for it. Types that do not implement it are inserted with the text
of append_to_string, as to_string would write them.

**Satisfied by:** [`String`](#string-1), `StringLiteral`.

## StringParsable

```rlc
trait<T> StringParsable:
    fun parse_string(T result, String buffer, Int index) -> Bool
```

A type that chooses how it is read from text. One that implements
`StringSerializable` must implement it too, to be read back.

`parse_string` reads from the character at `index` on and moves `index`
after what it read. It returns false if that is not a value of the type.

**Satisfied by:** [`BInt`](bounded_arg.md#bint), `Bool`, [`BoundedVector`](collections/vector.md#boundedvector), `Byte`, [`Dict`](collections/dictionary.md#dict), `Float`, [`Hidden`](hidden.md#hidden-1), `Int`, [`LinearlyDistributedInt`](bounded_arg.md#linearlydistributedint), [`String`](#string-1), [`Vector`](collections/vector.md#vector), every [`Enum`](enum_utils.md#enum).

## Functions

```rlc
fun s(StringLiteral literal) -> String
```

Turns a literal into a String, as in `"hey"s + " bye"s`.

```rlc
fun append_to_string(StringLiteral x, String output)
```

Appends the characters, without quotes.

```rlc
ext fun append_to_string(Int x, String output)
ext fun append_to_string(Byte x, String output)
ext fun append_to_string(Float x, String output)
```

Appends a number. A Float has as many digits as it takes to read the same
number back.

```rlc
fun append_to_string(Bool x, String output)
```

Appends `true` or `false`.

```rlc
fun<T, Int X> append_to_string(T[X] to_add, String output)
fun<T> append_to_string(Vector<T> to_add, String output)
fun<T, Int dim> append_to_string(BoundedVector<T, dim> to_add, String output)
```

Appends the elements, as `[1, 2, 3]`.

```rlc
fun<Enum T> append_to_string(T to_add, String output)
```

Appends the name of the member of an enum.

```rlc
fun<T> to_string(T to_stringyfi, String output)
```

Appends to `output` what `to_string` returns.

```rlc
fun<T> to_string(T to_stringyfi) -> String
```

Returns any value as text, which `from_string` can read.

```rlc
fun append_formatted(StringLiteral value, String output)
```

```rlc
fun<T> insert_formatted(T value, String output)
```

Inserts `value` in `output` the way a format string does.

```rlc
fun<T> join(Vector<T> values, StringLiteral separator) -> String
```

Concatenates the elements of `values`, written as format strings insert
them, with `separator` between them.

```rlc
fun<T, Int N> join(T[N] values, StringLiteral separator) -> String
```

Concatenates the elements of an array, as for a Vector.

```rlc
fun is_space(Byte b) -> Bool
```

Whether a character is a space, a new line or a tab.

```rlc
ext fun is_alphanumeric(Byte b) -> Bool
```

Whether a character is a letter or a digit.

```rlc
fun is_open_paren(Byte b) -> Bool
```

Whether a character is one of `([{`.

```rlc
fun is_close_paren(Byte b) -> Bool
```

Whether a character is one of `)]}`.

```rlc
ext fun parse_string(Int result, String buffer, Int index) -> Bool
ext fun parse_string(Byte result, String buffer, Int index) -> Bool
ext fun parse_string(Float result, String buffer, Int index) -> Bool
```

Reads a number. Fails if an Int or a Byte is out of its range. A Byte goes
from -128 to 127.

```rlc
fun length(StringLiteral literal) -> Int
```

The number of characters of a literal.

```rlc
fun parse_string(Bool result, String buffer, Int index) -> Bool
```

Reads `true` or `false`.

```rlc
fun<T, Int X> parse_string(T[X] result, String buffer, Int index) -> Bool
```

Reads as many elements as the array has, as `[1, 2, 3]`.

```rlc
fun<T> parse_string(Vector<T> result, String buffer, Int index) -> Bool
```

Reads the elements, as `[1, 2, 3]`, in place of those that the vector has.

```rlc
fun<T, Int x> parse_string(BoundedVector<T, x> result, String buffer, Int index) -> Bool
```

Reads the elements, as `[1, 2, 3]`, in place of those that the vector has.
Fails if they are more than it can hold.

```rlc
fun<Enum T> parse_string(T result, String buffer, Int index) -> Bool
```

Reads the name of a member of an enum.

```rlc
fun<T> from_string(T result, String buffer) -> Bool
```

Reads `result` from the text that `to_string` writes. Returns false if
`buffer` does not start with a value of its type.

```rlc
fun<T> from_string(T result, String buffer, Int index) -> Bool
```

The same, from the character at `index` on. `index` is moved after what is
read.
