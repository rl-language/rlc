# Variadic classes and type transformations

See the [language reference](sphinx_doc/language-reference.md) for current syntax and the [interface guide](pygame_ui.md) for examples in a complete generator.

A trailing type parameter with `...` binds zero or more types. In a class
body, place the dots after the field name to declare one field per element.

```rl
cls<Source, Fields...> Container:
    Fields fields...
    Int spacing
```

`Container<Game, Int, Bool>` has fields `fields_0`, `fields_1`, and
`spacing`. With `Container<Game>` only `spacing` remains. The source type
is available to generic functions without storing an instance of the game.
The generated names are ordinary field names. Reserve the prefix followed
by an underscore and a number for the expansion.

A function can deduce the pack from a concrete argument and forward it.

```rl
fun<S, F...> copy_view(Container<S, F...> view) -> Container<S, F...>:
    return view
```

Use `for name, value of view:` to iterate over the concrete fields in order,
including ordinary fields such as `spacing`. This is a type pack facility.
Function calls still take a fixed number of values.

## Choosing a representation

A parameter written `type<Int> T` accepts the type Int. A parameter written
`type T` accepts any type. Overloads have the same number of parameters,
parameter kinds and result kind. The compiler selects the most specific
matching pattern when the arguments become concrete. If two patterns
match and neither is more specific, the call is ambiguous.

```rl
cls Number:
    Int width

cls Checkbox:
    Bool on

fun to_py_ui(type<Int> T) -> type:
    return Number

fun to_py_ui(type<Bool> T) -> type:
    return Checkbox

fun to_py_ui(type T) -> type:
    let fields = field_types(T)
    return Container<T, to_py_ui(fields)...>
```

Here `fields` holds a compile-time list of types. Writing `fields...`
forwards them unchanged. Writing `to_py_ui(fields)...` applies the type
function to each element before instantiating the container. A single
expansion supplies the entire trailing pack. For a class with no fields
the expansion makes no calls.

For types with their own structure, a pattern can bind template parameters.
An array keeps its length even when its element type changes.

```rl
cls<T, Int N> Row:
    T[N] cells

fun<T, Int N> to_py_ui(type<T[N]> V) -> type:
    return Row<to_py_ui(T), N>
```

Use `static_print(to_py_ui(Game))` to inspect the result and
`let ui : to_py_ui(Game)` to construct a configurable value. The generic
fallback above expects a class. Supply leaf overloads for other kinds and
for recursive structures where descent should stop.

See [the tic-tac-toe test](../tool/rlc/test/variadic_ui.rl) for a complete
example. The reflected action frame includes its internal resume index.
The example generates Python for one widget and leaves interaction
handling to the application.

## Mapping types with `map`

A top-level `map` groups unary compile-time functions that return types.
For example, the following rules can replace the overloads above and add
a mapping for floating-point values.

```rl
map to_py_ui:
    Int, Float -> Number
    Bool -> Checkbox
    for<T, Int N> T[N] -> Row<to_py_ui(T), N>
    for<T> T -> Container<T, to_py_ui(field_types(T))...>
```

Each comma-separated input declares a separate overload. The first line
declares one for `Int` and another for `Float`. Each `for<...>` binds
template parameters for its own line. Every input on that line must
allow the compiler to deduce all of them.

The compiler selects the most specific matching overload regardless of
line order. You can extend a mapping in another module with another
`map to_py_ui` block or an ordinary `fun` overload. The final rule here
recursively maps the fields of any remaining class. Both `field_types(T)`
and `alternative_types(T)` can supply a list directly inside an expansion.

See [the cross-module test](../tool/rlc/test/type_map.rl) for a backend
that maps vectors and arrays and an application that adds a player widget.
