# Value template arguments

See the [language reference](sphinx_doc/language-reference.md) for current syntax and the [interface guide](sphinx_doc/game-interfaces.md) for examples in a complete generator.

A template parameter declared with a type in place of a trait receives a
value of that type instead of a type:

```rl
enum Palette:
    none
    red
    blue

cls Rgb:
    Int r
    Int g
    Int b

cls Face:
    StringLiteral text
    Palette | Rgb color

cls<Face[3] Faces> Cell:
    Bool unused

cls<Float F> Scale:
    Bool unused

cls<Palette P> Tint:
    Bool unused
```

`Int`, `Float`, `Bool`, `Byte`, `StringLiteral`, enums, classes whose
fields are themselves such types, alternatives of them, either named with
`using` or written inline as in `cls<Palette | Rgb C>`, and arrays can be
value parameters. `Int`
parameters, as in `cls<Int N>`, work as before.

## Literals

Arguments are written as literals:

```rl
using Mark = Cell<[
    Face{},
    Face{text: "X", color: red},
    Face{"O", Rgb{120, 150, 230}}
]>

let s : Scale<0.5>
let t : Tint<Palette::blue>
```

* numbers, with a leading `-` for negative ones, strings and `true` or
  `false`;
* `[a, b, c]` for arrays, which must have exactly the size of the array
  type;
* an enum member, alone as `blue` or qualified as `Palette::blue`;
* `Name{...}` for a class, where `Name` must name the class of the
  parameter or an alias of it. Fields are given either all in order or all
  by name, and fields that are left out keep their default value: `0`,
  `0.0`, `false`, `""`, the first member of an enum, the first type of an
  alternative;
* for an alternative, a literal of one of its types. A literal that fits
  more than one type, such as a member name that two enums share, is an
  error; qualify it instead.

Template arguments, values included, can span several lines.

## Arrays of any length

The size of an array parameter can be an earlier `Int` parameter:

```rl
cls<Int N, Face[N] Faces> Row:
    Bool unused

using Two = Row<[Face{}, Face{text: "X"}]>
using Three = Row<3, [Face{}, Face{}, Face{}]>
```

When the size parameter is left out, it is deduced from the length of the
array literal. It is still part of the type, so `Two` prints as
`Row<2, [Face{}, Face{text: "X"}]>`, and functions that take a `Row` name
both parameters:

```rl
fun<Int N, Face[N] Faces> count(Row<N, Faces> row) -> Int:
    return N
```

A size that cannot be deduced, because it belongs to a parameter that is
not an array literal, must be given explicitly.

## Using the values

Inside a function, a value parameter is a constant of its type:

```rl
fun<Face[3] Faces> second(Cell<Faces> cell) -> StringLiteral:
    return Faces[1].text

fun<Palette P> tint(Tint<P> t) -> Int:
    return as_int(P)
```

As with `Int` parameters, the values are deduced from the arguments of a
call. A value parameter cannot be the type of a value: `fun<Int N> f(N x)`
is an error.

## Values are part of the type

Two types are the same when their values are equal, however they were
written: `Tint<blue>` and `Tint<Palette::blue>` are one type. Types print
their values leaving out fields that hold their default value in
`static_print` and in errors, and `static_print` lays out a type that does
not fit in 80 columns as a tree, one argument per line:

```text
Cell<[
    Face{},
    Face{text: "X", color: red},
    Face{text: "O", color: Rgb{r: 120, g: 150, b: 230}}
]>
```

The formatter instead keeps literals as they were written, and breaks a
type that does not fit in 80 columns at its brackets, one element per line.

When a class with value arguments is named by `using`, the wrappers in C,
C++, Python and the other languages use the alias name for it instead of
a name mangled from the values.

This makes types usable as data that the compiler checks, as the pygame
interfaces do (see [the guide on interfaces](sphinx_doc/game-interfaces.md)).

## Not yet supported

* constant values from `const` declarations as arguments.

## Function references

A generator can take a unique, non-template free function as a template
argument. Write its name without quotes.

```rl
cls<Function F> Handler:
    Bool unused

fun increment(Int n) -> Int:
    return n + 1

using Next = Handler<increment>

fun<Function F> handler_name(Handler<F> handler) -> StringLiteral:
    return function_name(F)
```

For a unique non-template method on a concrete class, write
`Handler<Counter::add>`. The class and method name together identify
the specialization. `function_is_member(F)` returns true for this reference
and `function_name(F)` returns `"add"`. The receiver is the first input,
so `F(counter, n)` calls `counter.add(n)`.

Compile-time code can inspect `function_inputs(F)` in declaration order
and `function_result(F)` for the return type.

A template function can call F as any other function.

```rl
fun<Function F> handle(Handler<F> handler, Int n) -> String:
    let result = F(n)
    if result is StringSerializable:
        return to_string(result)
    return "something else"s
```

The call returns a `function_result(F)`. As with a T, only what traits
provide can be done with it until its type is checked with `is`.
The arguments must have exactly the types that the function takes. This is
checked when the template is instantiated.
