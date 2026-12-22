# values.rl

## Free Functions

- **Function**: `quoted(String text) -> String`

```text
 text between double quotes, with quotes, backslashes and newlines escaped
 as both Python and JavaScript read them
```

- **Function**: `quoted(StringLiteral text) -> String`
- **Function**: `palette_name(Palette color) -> StringLiteral`

```text
 the names of Palette, as pygame and the canvas know them
```

- **Function**: `lowest<min : Int, max : Int>(BInt<min, max> value) -> Int`
- **Function**: `first_face<T>(T value) -> Int`
- **Function**: `enum_names<V>(V value) -> Vector<String>`

```text
 the names of the members of the enum V, in order
```

## Traits

## Trait Bounded

```text
 the smallest value of a type a cell shows, which shows its first face
```

- **Function**: `lowest(T value) -> Int`

## Trait EnumMembers

```text
 the functions the compiler declares for each enum
```

- **Function**: `max(T value) -> Int`
- **Function**: `from_int(T value, Int index)`
- **Function**: `as_string_literal(T value) -> StringLiteral`
