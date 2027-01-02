# Rulebook language reference

Use this page to look up syntax, type rules and compiler options. For a first example, start with the [language tour](language_tour.md) or the [reinforcement learning tutorial](tutorial.md). The [standard library](stdlib/index.rst) lists module APIs.

```{contents} Language reference
:local:
:depth: 4
```

## RLC

`rlc` is the Rulebook compiler. It has a command-line interface similar to that of gcc and clang. Given a minimal `rl` file:

```rlc
# example.rl
import serialization.print

fun main() -> Int:
    print("hello world")
    return 0
```

You can compile it from the command line with:

```bash
rlc example.rl -o compiled
```

And then test that it works with:

```bash
# Linux / macOS
./compiled
# Windows
./compiled.exe
```

The compilation pipeline works as follows:
* The file passed on the command line (example.rl in this case) is parsed, and so recursively are all the files named by `import` statements appearing in the input file.
* The program composed of all imported files is then compiled.
* The program is then linked against the rlcruntime library, yielding an executable file.

### Static and Shared Libraries

On Linux, `--compile` emits a relocatable object. To build a static archive, pass the object to `ar`.

```bash
rlc example.rl --compile -o example.o
ar rcs libexample.a example.o
```

Link the runtime into the final executable when using the archive. To let `rlc` link a shared library directly, run the following command.

```bash
rlc example.rl --shared -o libexample.so
```

### C/CPP and Python Wrappers

Generate a C header for the functions exported by your library.

```bash
rlc example.rl --header -o example.h
```

For Python on Linux, generate a wrapper and its companion library from the same sources. Keep both files together so the wrapper can find the library.

```bash
rlc example.rl --python -o wrapper.py
rlc example.rl --shared --pylib -o lib.so
```

See [Interoperation](interoperating.md) for examples of calling Rulebook from a host program.

### Optimization Level and Debug Symbols

Optimizations can be enabled with the flag `-O2`:
```bash
rlc file.rl -o file.exe # no optimizations
rlc file.rl -o file.exe -O2 # optimizations
```

Debug symbols can be emitted with `-g`.

## Rulebook Language

This section describes the language features of the `Rulebook` language.

### Rulebook Types

Rulebook types are composed of primitive types, array types, alternative types, function types, enum types, and class types. `rlc` types have the same ABI as `C` types, making them interoperable.

Primitive types are:
* **Int**, a signed 64-bit integer (`int64_t` in C)
* **Float**, a 64-bit floating point number (`double` in C)
* **Byte**, a signed 8-bit integer (`int8_t` in C)
  * For these numeric types, usual operations such as `+`, `-`, `*`, `/`, `%` are defined as built-in operations.
* **Bool**, an 8-bit type with the same behavior as C++ bool.
  * For Bool types, the following built-in operations are defined: `and`, `or`, `!`. `and` and `or` are short-circuiting.
* **StringLiteral**, a reference to a zero-terminated string literal.
* **`OwningPtr<T>`**, a pointer to storage for elements of type `T`.
  The standard library uses it inside `Vector<T>`. The vector tracks the
  size and capacity, constructs new storage when it grows, and destroys
  the old elements before freeing that storage. References into the old
  allocation become invalid. Use `Vector<T>` from `collections.vector`
  for a dynamically sized sequence.

### Enum Types

Enum types are declared with enum declarations, and they are converted to a class type that contains a single `Int` called `value`.

The syntax of enums is:
```rlc
enum Color:
  red
  blue

fun return_enum() -> Color:
  return Color::red

fun red_value() -> Int:
  return Color::red.value
```

Enums can declare functions in their body as well:
```rlc
enum Color:
  red
  blue
  fun name() -> String:
    if self == Color::red:
       return "red"s
    if self == Color::blue:
       return "blue"s
    return "unreachable"

fun red_name() -> String:
  return Color::red.name()
```

Finally, enums have a special syntax to write code such as the one in the last snippet faster. You can specify an enum member clause in each field of an enum.

```rlc
enum Color:
  red:
    String name = "red"s
  blue:
    String name = "blue"s

fun red_name() -> String:
  return Color::red.name()
```

The last two snippets generate the same code.

### Array Types

Array types are composed of a compile-time known size and an underlying type:
```rlc
let x: Int[10]
x[2] = 1
x[1] = x[2] + 2
```

Array accesses are checked by default on optimization level 0, and not checked on optimization level 2. The check can be enabled and disabled with `--emit-bound-checks=true/false`.

### Alternative Types

Alternative types are used to describe objects that can be of two different types. For example, an object that can be a `Float` or an `Int` can be declared as:
```rlc
let x: Float | Int
```

Declaration statements such as this one will initialize `x` to be an alternative that contains the first possible type of the list. In this case, the content will be `0.0`.

Objects of type alternative can be assigned from any right-hand operand that is either an alternative type with the same alternatives or any of the possible types of the alternative. For example:
```rlc
let x: Float | Int
x = 0     # valid
x = 1.0   # valid
x = true  # invalid

let y: Float | Int
y = 3     # valid
x = y     # valid
```

Alternative types can be upcasted with the use of type guards. For example, the following snippet of code is valid and will ensure that `y` will always be of type `Float`:
```rlc
let x: Float | Int
if x is Float:
  using T = type(x)
  let y: T
  y = 0.0
```

### Class Types

Class types are the most common type of user-defined type. A class includes both members and methods. For example, a tic-tac-toe board can be defined as follows:
```rlc
cls Board:
    BInt<0, 3>[3][3] slots
    Bool player_turn
```

Member variables whose names start with `_`, such as `_player_turn`, are not accessible from outside the file in which they have been declared.

The default value of a member when an object is constructed can be overridden by defining the `init` method:
```rlc
import serialization.print

cls IntegerThatStartsAt3:
  Int x
  fun init():
    self.x = 3

fun main() -> Int:
  let x: IntegerThatStartsAt3
  print(x)  # prints: {x: 3}
  return 0
```

If you override the `init` method, you will need to invoke the `init` method of all the member fields yourself.

The default destruction behavior can be overridden by defining a custom `drop` member function. This should be done only if you are doing some kind of low-level programming. If you override the destructor, you will need to call the destructor of the member fields yourself.

### Function Types

A function signature describes its parameter types in declaration order
and its result type. For example, `fun scale(Int x, Float factor) -> Float`
has two inputs, `Int` and `Float`, and one result, `Float`. If the
declaration omits the result, `function_result` reports `Void`.

A signature alone does not identify a particular function. To pass a
specific declaration to a generator, use a [function reference](#function-references).
The compiler can then inspect both the signature and the declared name.

### Functions

Free functions are declared at global scope. A function declared inside a class is a member function. The simplest function that can be declared is a function with no arguments and no return values:
```rlc
fun NAME():
  return
```
The previous snippet declares a function called `NAME`, with no parameters and no return value, that does nothing.

Functions that return a value must declare their intention by specifying the return type before the `:` in their signature:
```rlc
fun return_5() -> Int:
  return 5
```
The previous snippet declares a function called `return_5` with no arguments that returns an integer.

Functions can have arguments by specifying them as a comma-separated list in the signature brackets:
```rlc
fun sum(Int first, Int second) -> Int:
  return first + second
```
Function arguments have a type and a name, and the type must be specified before the name.

All arguments of functions are passed by reference. Function return types may be marked with `ref`. If they are, the value returned by the function is not returned by copy, but by reference. More on this later, in the call expressions section.

#### Visibility

Functions whose names start with `_`, such as `_add`, are not visible from outside the file in which they have been declared.

#### Keeping a function out of its callers

With `-O2`, the compiler can copy the body of a function into the functions that call it. This makes calls faster, but a large function called from many places ends up copied many times. `@never_inline`, on the line before a function, keeps a single copy of it:
```rlc
@never_inline
fun report_failure(Int code):
  ...
```
Use it on functions that are large, called from many places and rarely run, such as the one that gives more memory to a full `Vector`. The annotation does not change what a program does. It works on methods and on templates too, where each instance is a single copy. Compile time functions cannot have it.

#### Template Functions

Write template parameters between the declaration keyword and the name.
A bare parameter such as `T` stands for a type. A function call deduces
the parameters by matching the declared argument types against the
types of the arguments. The compiler checks the resulting specialization
with the concrete types.

```rlc
cls<T> Box:
    T value

fun<T> unbox(Box<T> box) -> T:
    return box.value

fun main() -> Int:
    let box : Box<Int>
    box.value = 42
    return unbox(box) - 42
```

Here `unbox(box)` deduces `T` as `Int`. An occurrence of the same
parameter in another argument must agree. A trait before a type
parameter restricts which types can match it.

A type implements a trait when the functions the trait asks for exist. They can
be functions of the class too:

```rlc
trait<T> Deck:
    fun draw(T deck) -> Int

cls Ring:
    Int next

    fun draw() -> Int:
        self.next = self.next + 1
        return self.next

fun<Deck T> draw_two(T deck) -> Int:
    return deck.draw() + draw(deck)

fun main() -> Int:
    let ring : Ring
    return draw_two(ring) - 3
```

Inside the template, `deck.draw()` and `draw(deck)` are the same call, however
`draw` was written.

The arguments of a call do not always tell every parameter. Write the
template arguments after the name of the function:

```rlc
import range

cls Dog:
    Int age

fun<T> make() -> T:
    let result : T
    return result

fun<Int N, T> copies(T value) -> T[N]:
    let result : T[N]
    for i in range(N):
        result[i] = value
    return result

fun main() -> Int:
    let dog = make<Dog>()
    return dog.age + copies<3>(4)[2] - 4
```

The ones that are not written at the end, as `T` in `copies<3>(4)`, are
deduced. A method is called in the same way, `box.convert<Float>()`,
without the parameters of its class. What is written must fit the
parameter: a type that has the trait, a value, a member of an enum or a
function. `f<>()` gives an empty pack.

A name followed by `<` starts template arguments only when what follows
can be read as such, and the `>` is followed by `(`. Otherwise `<` compares,
as in `a < b`.

A class can restrict its parameters in the same way. `Widget... Kinds`
restricts every type of a pack:

```rlc
trait<T> Widget:
    fun is_widget(T kind)

cls Label:
    Int text

cls Circle:
    Int radius

fun is_widget(Label kind):
    return

cls<Widget... Kinds> Column:
    Kinds children...

fun main() -> Int:
    let column : Column<Label, Label>
    return 0
```

`Column<Label, Circle>` is an error where it is written:

```text
error: Circle is not a Widget, so it cannot be an argument of Column
```

A template can write `Column<T>` without knowing whether `T` is a `Widget`.
It is checked when the template is used, once `T` is known.

When only one class makes sense, write `Exactly` instead of a trait:

```rlc
cls<Int Radius> Circle:
    Bool unused

cls<Exactly<Circle> K> Named:
    K kind

fun main() -> Int:
    let named : Named<Circle<3>>
    return 0
```

`Named` takes a `Circle` with any arguments, and `Named<Int>` is an error:

```text
error: Int is not a Circle, so it cannot be an argument of Named
```

A map can use it too, as in `map shape_of -> Exactly<Circle>:`. A function does not
need it, since it can take a `Circle<Radius>`.

##### Traits with parameters

A trait can have parameters before the type that implements it. They are types or
values, such as a number or a member of an enum:

```rlc
enum Language:
    english
    italian

cls<Language L> Text:
    Bool unused

trait<Language L, T> Written:
    fun write(Text<L> text, T value) -> Int

fun write(Text<Language::english> text, Bool value) -> Int:
    return 1

fun main() -> Int:
    if !(true is Written<Language::english>):
        return 1
    if true is Written<Language::italian>:
        return 2
    return 0
```

`Bool` can be written in English, because there is a `write` for it, but not in Italian.

A template parameter of a function, or of an action function, can ask for such a
trait. Its arguments are always written:

```rlc
trait<Value, T> Deck:
    fun draw(T deck) -> Value

cls Ring:
    Int next

    fun draw() -> Int:
        self.next = self.next + 1
        return self.next

fun<Deck<Int> T> draw_two(T deck) -> Int:
    return deck.draw() + deck.draw()

fun main() -> Int:
    let ring : Ring
    return draw_two(ring) - 3
```

The arguments cannot be other template parameters, as `V` in `fun<V, Deck<V> T>`.
The parameters of a class can only ask for traits without parameters.

##### Value template arguments

A parameter declared with a value type, such as `Int N`, binds a
constant. The value contributes to the identity of the specialization.
Inside the function, `N` can be used as an integer or an array length.
It cannot serve as a variable's type.

```rlc
cls Column:
    StringLiteral name
    Bool optional

cls<Int N, Column[N] Columns> Schema:
    Bool strict

using Log = Schema<[Column{"time"}, Column{name: "message", optional: true}]>

fun<Int N, Column[N] Columns> count(Schema<N, Columns> schema) -> Int:
    return N

fun main() -> Int:
    let schema : Log
    return count(schema) - 2
```

The array literal supplies the omitted length. `Schema<2, [...]>` spells
it explicitly. The function pattern names both parameters. An explicit
length must agree with the number of elements.

Value arguments accept literals for `Int`, `Byte`, `Float`, `Bool`,
`StringLiteral`, enums, and arrays, classes and alternatives composed of
these types. A named `const` declaration cannot replace a literal here.

* Give class fields in declaration order or by name. Use one style per
  literal. Omitted fields take their defaults, so `Column{"time"}` and
  `Column{name: "time", optional: false}` denote the same value.
* An enum member can be qualified or inferred from the expected type.
  Qualify the member when several branches of an alternative would accept
  its name. An ambiguous literal is an error.
* Split long lists across lines inside the brackets. A `using` alias can
  name the resulting specialization.

##### Function references

A `Function` parameter accepts a free function such as `increment` or an
unbound method such as `Counter::add`. Use the name of the declaring
class to qualify the method. Overloads and templates are rejected.
Two classes with a method of the same name give distinct specializations.

```rlc
cls<Function F> Handler:
    Bool enabled

fun increment(Int n) -> Int:
    return n + 1

fun accepts_numbers(type F) -> Bool:
    for A in function_inputs(F):
        if !(A is Int):
            return false
    return function_result(F) is Int

fun<Function F> valid(Handler<F> handler) -> Bool:
    return accepts_numbers(F)

fun main() -> Int:
    let handler : Handler<increment>
    if valid(handler):
        return 0
    return 1
```

The reference supplies compile-time metadata without adding a field to
`Handler`. A generator can inspect the signature and emit a call using
`function_name(F)`. A template can also call `F` directly. Pass the receiver
first for a method. For example, with `Handler<Counter::add>`, the call
`F(counter, n)` invokes `counter.add(n)`. The arguments must match the
input types exactly. Check the result type with `is` before using it as
a concrete type.

##### Variadic types and pack expansion

A trailing type parameter with `...` captures zero or more types.
Dots after a field name expand that field once per type, in order.
Dots after a type argument forward the pack to another specialization.

```rlc
cls<T...> Record:
    T values...
    Bool dirty

fun<T...> copy_record(Record<T...> row) -> Record<T...>:
    return row

fun main() -> Int:
    let row : Record<Int, Bool>
    row.values_0 = 7
    row.values_1 = true
    let other = copy_record(row)
    return other.values_0 - 7
```

The fields are `values_0`, `values_1` and `dirty`. For `Record<>` only
`dirty` remains. Avoid declaring fields that collide with generated
names. A pack expands types in a trailing argument position. The
function still takes one value.

A compile-time list such as `field_types(T)` or `alternative_types(T)`
can supply a pack. `Record<field_types(T)...>` forwards the types.
`Record<encode(field_types(T))...>` calls the type function `encode`
once per element, then supplies its results. An empty expansion makes
no calls. A bare pack in a scalar position is an error.

#### Compile Time Functions

A function with at least one parameter declared with `type`, or that returns `type`, is a compile time function: the compiler evaluates it while it type checks the program, and it does not exist in the compiled program.

A compile time function that returns `type` can be called wherever a type is expected, and the call is replaced by the type it returns.

```
import collections.vector

fun storage(type T) -> type:
    if T is Int:
        return Float
    return Vector<T>

fun average(storage(Int) values) -> storage(Int):
    return values / 2.0

fun main() -> Int:
    let x : storage(Int)   # Float
    let y : storage(Bool)  # Vector<Bool>
    return 0
```

Besides types, compile time functions can take and return `Int`, `Bool`, `Float` and `StringLiteral` values. A function that returns a value is called like any other function, and the call is replaced by a constant. A type is passed to it by name, or with `type` before it when it is not a plain name. An `Int` parameter can also be used as an array size, and receives integer literals in calls written where a type is expected.

```
fun is_number(type T) -> Bool:
    return T is Int or T is Float

fun label(type T) -> StringLiteral:
    if is_number(T):
        return "number"
    return "other"

fun grid(type T, Int n) -> type:
    return T[n]

fun main() -> Int:
    let a = is_number(Int)                  # true
    let b = is_number(type Vector<Int>)     # false
    let c = label(Bool)                     # "other"
    let g : grid(Int, 4)                    # Int[4]
    return 0
```

The body of a compile time function can contain `let` declarations, assignments, `if` statements, `while` loops, `for` loops over lists, `break`, `continue`, `return` statements, `static_print`, literals, arithmetic and comparisons, the boolean operators `and`, `or` and `!`, `is` expressions (against types, traits and `Alternative`), field accesses and calls to compile time functions. It cannot call ordinary functions. The arguments of a call outside of a compile time function must be known at compile time: literals, types, and expressions and calls that combine them.

A variable can hold a type, as in `let F = T` or `let F = Int`. Like a `type` parameter, it can be used where a type is expected, as in `return F[3]`, and an `Int` variable can be used as an array size. Variables are copied when declared or assigned, so compile time functions cannot declare references with `ref`. A `while` loop stops with an error after a million iterations. Inside compile time functions `==` and `!=` also compare `StringLiteral` values, such as field names.

```
fun triangle(type T, Int n) -> Int:
    let total = 0
    let i = 0
    while i < n:
        i = i + 1
        total = total + i
    return total

fun row(type T, Int n) -> type:
    let size = n * 2
    let Element = T
    return Element[size]
```

##### Parameters and Compile Time Classes

The parameters of a compile time function refer to the arguments of the call: assigning a parameter, or a field of it, changes the variable the caller passed, including a variable holding a type. An argument that is not a variable, such as a literal, is passed as a temporary copy. A compile time function can return nothing, in which case `return` has no value. Such a function can only be called inside other compile time functions, as a statement.

```
fun bump(type T, Int n):
    n = n + 1

fun twice_bumped(type T, Int start) -> Int:
    let x = start
    bump(T, x)
    bump(T, x)
    return x
```

A field declared with `type` holds a type. A class with such a field, directly or through the type of another field, exists only while the program is compiled. A function whose signature mentions it is a compile time function, even without a `type` parameter, so a compile time class can carry state through a recursive walk of a type. A variable declared as `let t : type` holds a type too and must be assigned before it is read.

```
cls Point:
    Int x
    Float y

cls Visit:
    Int count
    type last

fun record(type T, Visit visit):
    visit.count = visit.count + 1
    visit.last = T

fun visit_fields(type T) -> Visit:
    let visit : Visit
    for F in field_types(T):
        record(F, visit)
    return visit

fun last_field(type T) -> type:
    let visit = visit_fields(T)
    let result : type
    result = visit.last
    return result

fun main() -> Int:
    static_print(visit_fields(Point))  # Visit{count: 2, last: Float}
    let x : last_field(Point)
    return 0
```

Ordinary classes whose fields are `Int`, `Bool`, `Float`, `StringLiteral`, types or such classes can be used in compile time functions too, unless the program declares an `init`, `assign` or `drop` function for them, since compile time evaluation would not run it. A class declared without a field initializer starts with zero, `false`, an empty string and unassigned types. Instances of classes cannot leave compile time functions: outside of them a call returning one can only be printed with `static_print`, and a variable of a compile time class or of kind `type` is an error. Compile time classes cannot have member functions.

##### Reflection

These builtin compile time functions describe a type:

| Call | Result |
| --- | --- |
| `type_name(T)` | the name of `T` as a `StringLiteral`, such as `"Vector<Int>"` |
| `field_count(T)` | the number of fields of the class `T` |
| `field_names(T)` | the list of the names of the fields of the class `T` |
| `field_types(T)` | the list of the types of the fields of the class `T` |
| `is_class(T)`, `is_alternative(T)`, `is_array(T)` | whether `T` is a class, an alternative or an array, as a `Bool` |
| `is_enumeration(T)` | whether `T` was declared with `enum`, as a `Bool` |
| `alternative_count(T)` | the number of types of the alternative `T` |
| `alternative_types(T)` | the list of the types of the alternative `T` |
| `array_size(T)` | the number of elements of the array `T` |
| `element_type(T)` | the type of the elements of the array `T` |
| `function_name(F)` | the unqualified function name as a `StringLiteral` |
| `function_is_member(F)` | whether the reference names a method |
| `function_inputs(F)` | the parameter types in order, including the receiver first for methods |
| `function_result(F)` | the return type, or `Void` for a function with no result |
| `source_location(call)` | the selected result location of a type-returning compile-time call |
| `path_root(P)` | the type at the start of a path |
| `path_steps(P)` | the ordered list of field and index step types, excluding the root |
| `field_paths(P)` | child paths for the fields at path `P`, in declaration order |
| `indexed_path(P)` | the path obtained by appending one index step to `P` |

The functions that describe a class, an alternative or an array fail at compile time when `T` is a different kind of type, so test the kind first. In an expression, an array type must be written after `type`, as in `array_size(type Int[4])`, because `Int[4]` there indexes `Int`. `element_type(T)` returns a type, so outside compile time functions it can only be used where a type is expected, as in `let x : element_type(Point[4])`.

`type_name`, `field_count`, `alternative_count`, `array_size` and the `is_` functions can be used anywhere. The lists exist only while the program is compiled: they can be used in compile time functions and `static_print`, and are read with an index, as in `field_names(T)[i]`, or with a `for` loop, as in `for F in field_types(T)`. An element of `field_types` is a type, which can be stored in a variable and returned, passed to a compile time function or tested with `is`. A function of the program with the same name hides the builtin.

```
cls Point:
    Int x
    Float y

# the type of field i of T
fun field_type(type T, Int i) -> type:
    let F = field_types(T)[i]
    return F

fun count_ints(type T) -> Int:
    let count = 0
    for F in field_types(T):
        if F is Int:
            count = count + 1
    return count

# the position of the field called name, or field_count(T)
fun index_of(type T, StringLiteral name) -> Int:
    let i = 0
    for field in field_names(T):
        if field == name:
            break
        i = i + 1
    return i

fun main() -> Int:
    static_print(field_names(Point))      # ["x", "y"]
    static_print(field_types(Point))      # [Int, Float]
    static_print(count_ints(Point))       # 1
    static_print(index_of(Point, "y"))    # 1
    let y : field_type(Point, 1)          # Float
    let name = type_name(Point)           # "Point"
    return field_count(Point) - 2
```

A compile time function can walk a type recursively:

```
using Shape = Point | Int[2]

# the number of Int values stored in a T
fun ints(type T) -> Int:
    if T is Int:
        return 1
    if is_array(T):
        return array_size(T) * ints(element_type(T))
    let total = 0
    if is_alternative(T):
        for A in alternative_types(T):
            total = total + ints(A)
    if is_class(T):
        for F in field_types(T):
            total = total + ints(F)
    return total

fun main() -> Int:
    static_print(ints(Shape))     # 3
    return 0
```

A `for` loop in a compile time function iterates over a list, and its body is evaluated once for each element. It is different from `for name, value of object`, which iterates over the fields of a value of the program and cannot be used in compile time functions. A loop over the names and types of the fields together uses an index, as in `field_names(T)[i]` and `field_types(T)[i]`.

In an expression, `X[i]` always indexes `X`. To build an array type, write it where a type is expected, for example in the result of a compile time function such as `fun row(type T, Int n) -> type: return T[n]`.

In the body of a template function, the arguments of calls can depend on the template parameters. These calls, and the types written as calls such as `let values : storage(T)`, are evaluated separately for each instantiation of the template.

```
fun<T> describe(T value) -> Int:
    let kept : storage(T)       # Float for describe(3), Vector<Bool> for describe(true)
    if is_number(T):
        return 1
    return 0
```

Compile-time functions must be free functions. Type patterns allow overloads and deduction of template parameters as described in [Type Patterns and Maps](#type-patterns-and-maps). Calls cannot appear in class field types or global `using` aliases. Calls that depend on template parameters must occur in the function body, outside its signature. Evaluation stops with an error after 128 nested calls.

#### Static Print

`static_print(type T)` prints a type and `static_print(expression)` prints a value that is known at compile time, while the program is compiled. Each print is reported as a remark at the line of the statement.

```
fun storage(type T) -> type:
    static_print(type T)      # prints the argument of every call
    static_print(T is Int)    # true or false
    if T is Int:
        return Float
    return Vector<T>

fun main() -> Int:
    static_print(type storage(Bool))   # Vector<Bool>
    static_print(true and !false)      # true
    let x = 4
    static_print(x is Int)             # true
    return 0
```

Inside a compile time function it prints each time a call is evaluated, in a template function whose argument depends on the template parameters it prints once for each instantiation, elsewhere it prints once when the enclosing function is type checked. It can print the values that compile time function calls accept as arguments. `static_print(x)` on a variable is an error.

### Type Patterns and Maps

Use a type pattern to select a compile-time function by the structure
of a type. `type T` accepts any type, `type<Int> T` accepts only `Int`,
and `type<T[N]> A` matches an array. In the last form `A` names the
whole array type. Declare `T` and `Int N` as template parameters to
capture its element type and length.

```rlc
fun<T, Int N> element(type<T[N]> A) -> type:
    return T

fun element(type T) -> type:
    return T

fun main() -> Int:
    let n : element(Int[4])
    let flag : element(Bool)
    if n is Int:
        if flag is Bool:
            return 0
    return 1
```

Overloads must agree on arity, parameter kinds and result kind. A
pattern is more specific if the other pattern accepts it and the
reverse does not hold. The compiler chooses a unique most specific
match once the arguments are concrete. Incomparable best matches are
ambiguous. Declaration order and import order do not break ties.

#### Declaring a map

A `map` groups one-input, type-returning overloads. Each line gives
one or more input patterns followed by `->` and the result type.
A comma creates a separate overload for each input. A leading `for<...>`
declares parameters local to the line. Every input on that line must
allow deduction of every declared parameter.

```rlc
cls<T, Int N> Block:
    T[N] entries

map storage:
    Bool, Byte -> Byte
    for<T, Int N> T[N] -> Block<storage(T), N>
    for<T> T -> T

fun main() -> Int:
    let data : storage(Bool[4])
    static_print(type storage(Bool[4]))
    if data is Block<Byte, 4>:
        return 0
    return 1
```

The array rule has the same pattern and result as
`fun<T, Int N> storage(type<T[N]> A) -> type` with body
`return Block<storage(T), N>`. The fallback matches any type. Add
overloads in another `map storage` block or with a type-pattern
function. Give a recursive map a terminating rule for each leaf.

The compiler registers the patterns before checking the results.
Map results can refer to action classes generated while checking
action bodies. A type needed earlier in a declaration must already
be available when the compiler checks that declaration.

#### Checking what a map gives

A map can say which trait its results must have:

```rlc
trait<T> Widget:
    fun is_widget(T kind)

cls Label:
    Int text

cls Circle:
    Int radius

fun is_widget(Label kind):
    return

map kind_of -> Widget:
    Int -> Label

fun main() -> Int:
    let kind : kind_of(Int)
    return 0
```

A rule `Bool -> Circle` is now an error, also in another file that writes
only `map kind_of:`.

```text
error: Circle is not a Widget, so kind_of cannot give it
```

A result that depends on a parameter, as in `for<T> T[2] -> T`, or on a
call is checked each time the rule is used. The trait does not choose
between rules. It must have a single parameter.

#### Locating the selected rule

`source_location(storage(Bool))` returns the location of the selected
result as a `StringLiteral` in `file:line:column` form. Two rules
returning the same type can have different locations. A bare type
such as `source_location(Byte)` has no selected result and is rejected.
Inside an interpreted generator, import `diagnostics` and pass the
location and a message to `error_at` to stop at the responsible rule.

### Paths and Index Bindings

A path identifies a type in context. For example, a serializer might
store two integer fields differently or override the representation
of a field only when reached through a particular parent.

```rlc
cls Reading:
    Int time
    Int count
    Int flags

cls Archive:
    Reading latest
    Reading[8] history

map wire:
    Int -> Int
    Reading.time -> Float
    Path<Reading, "flags"> -> Byte
    Archive.latest.time -> Bool
    for<I> Archive.history[I] -> Reading

fun main() -> Int:
    static_print(type wire(Archive.latest.time))
    static_print(type wire(Archive.latest.flags))
    static_print(type wire(Archive.latest.count))
    return 0
```

The three calls print `Bool`, `Byte` and `Int`, respectively.
For a path argument a map searches in this order.

1. Try patterns for the full path, such as `Archive.latest.time`.
2. Remove one leading step at a time, rooting each remaining path
   at its enclosing type. Here the next candidate is `Reading.time`.
3. If no path matches, apply the ordinary rules to the leaf type,
   here `Int`. An unrestricted fallback participates at this stage.

Specificity resolves competing rules at the same stage. An ambiguity
is an error. The search stops at the first stage with matches.
A call with just `Reading` has no enclosing path. Ordinary compile-time
functions can accept a path as data without this map lookup.

#### Writing paths

In a type position, `Archive.history[I].flags` abbreviates
`Path<Archive, "history", I, "flags">`. The first argument is the
root type. A string names a field and a type denotes an index step.
A field must exist on its owner. An index follows the element type of
an array or the result of a member `get(Int)`, removing a returned
reference. An unknown field or a non-indexable owner is an error.

A dotted field distinguishes path syntax from array syntax. `T[N]`
still declares an array. Use `Path<T, Int>` to start with an index
when `T` is itself a collection. In a value expression, ordinary
field access and subscripting continue to read values.

#### Constructing and capturing indices

Start at `Path<Root>`. `field_paths(P)` returns a compile-time list
of child paths in field declaration order. It retains the full prefix
of `P`. `indexed_path(P)` appends an index to an indexable path.
These operations let a generic traversal construct the same paths
that a map author writes by hand.

```rlc
cls Matrix:
    Int[3][2] cells

cls<X, Y> Coordinates:
    Bool selected

map coordinates:
    for<X, Y> Matrix.cells[Y][X] -> Coordinates<X, Y>

fun main() -> Int:
    static_print(field_paths(type Path<Matrix>))
    static_print(type coordinates(indexed_path(indexed_path(Matrix.cells))))
    return 0
```

The first index selects a row and the second selects a column.
An automatically constructed step has type `PathIndex<Int, N>`,
where `N` counts preceding index steps from zero. Fields do not
increase the count. The second call therefore selects
`Coordinates<PathIndex<Int, 1>, PathIndex<Int, 0>>`. Shortening a path
during lookup preserves the original positions.

Write `Matrix.cells[Int][Int]` to match the two integer indices without
capturing them. A parameter such as `X` captures a **type** describing
a binding. Its position identifies which enclosing collection supplies
the runtime index. A backend can read that index when visiting an
element. No particular row or column is known when the map is checked.

#### Inspecting a path

Use `path_root(P)` to recover the starting type and `path_steps(P)`
to examine the route from the root to the leaf. Both require a path.
The list excludes the root, so `path_steps(type Path<LogBook>)` is
empty. A field becomes `PathField<"name">`. An index retains its
original type, including any captured position.

```rlc
cls Entry:
    Int code

cls LogBook:
    Entry[8] entries

fun inspect_path(type P) -> type:
    static_print(path_root(P))
    static_print(path_steps(P))
    return path_root(P)

fun main() -> Int:
    let book : inspect_path(LogBook.entries[Int].code)
    if book is LogBook:
        return 0
    return 1
```

The calls print `LogBook` and
`[PathField<"entries">, Int, PathField<"code">]`. Replacing the
argument with `indexed_path(LogBook.entries)` gives the same root
and the steps `[PathField<"entries">, PathIndex<Int, 0>]`.

Like `field_paths(P)`, the step list can be expanded into a variadic
class with `Record<path_steps(P)...>` inside a compile-time function.
The standard library declares `PathField` in `ui.emittable` and `PathIndex` in
`ui.ui_value`, for matching the generated types. The reflection builtins
themselves need no UI import.

### Field Iteration

In an ordinary function, `for name, value of object:` visits the
fields of a class in declaration order. Omit `name` if only the values
are needed. The optional name is a `StringLiteral`. The compiler checks
the body separately for each concrete field type.

```rlc
cls Counts:
    Int accepted
    Int skipped

cls Enabled:
    Bool first
    Bool second

fun<A, B> total(A counts, B enabled) -> Int:
    let result = 0
    for name, count, flag of counts, enabled:
        if flag is Bool:
            if count is Int:
                if flag:
                    result = result + count
    return result

fun main() -> Int:
    let counts : Counts
    counts.skipped = 4
    let enabled : Enabled
    enabled.second = true
    return total(counts, enabled) - 4
```

Parallel iteration pairs fields by **position**. The first object
supplies the name, so the second pair above is named `"skipped"`.
Each variable has its own field type. Different classes must have
equal field counts. When the counts depend on template arguments,
the check takes place once those arguments are known.

Use one loop variable per input, plus the optional leading name.
For an alternative the loop visits its member types and the name
describes the member type. In a compile-time function use
`for F in field_types(T):` to iterate over types.

### Format Strings and Generators

Import `string` for the formatting helpers. A `gen` declaration is
shorthand for a function returning `String` whose body returns one
multiline format string. Generators support template parameters,
member functions and ordinary overload resolution.

```rlc
import string

cls Point:
    Int x
    Int y

gen<T> describe(T value):
    """
    @for name, field of value:
        @name@ = @field@
    @end
    """

fun emit() -> String:
    let point : Point
    point.x = 2
    point.y = 5
    return describe(point)
```

Save this example as `point.rl` and run
`rlc point.rl --interpret=emit -o point.txt` with the standard library
on the include path. The file contains two lines, `x = 2` and `y = 5`,
with no trailing newline. A generator can also run in a compiled program.

#### Text and substitution

* Put the opening `"""` on a line followed only by an optional
  leader character. Put the closing `"""` first on its line after
  indentation. The closing indentation sets the margin removed
  from each line. Keep blank lines empty and use consistent indentation.
* The default leader is `@`. Choose `$`, `?` or a backtick immediately
  after the opening quotes to change it throughout the string.
  Double the leader to insert it literally. With the default leader,
  `@"` inserts a quote. Leave a space before a string literal in an
  expression, as in `@ "text"@`. Backslashes are literal.
* Enclose an expression between leaders, as in `@x + y@`.
  Strings are inserted without quotes. A `Formattable` implementation
  can customize insertion. Other values use `append_to_string`.
  Use `@to_string(name)@` when the output needs a quoted string.
* A multiline insertion aligns subsequent nonempty lines with the
  insertion column. The opening newline is omitted and one trailing
  newline is removed after expansion. Leave a final empty line to
  retain a newline.

#### Conditional and repeated text

Write `@if condition:`, `@else if condition:`, `@else:` and `@end`
on separate lines. Both `@for item in items:` and
`@for name, field of value:` use the corresponding loop rules.
Loop variables are local to the block. Use `join(items, separator)`
for a separated array or vector.

Directive lines emit no text. Align the branches and `@end` with
the opening directive. The first nonblank body line determines
the extra indentation removed from the block. Subsequent lines
can add indentation relative to that first line.

For a complete example combining maps, path reflection and generators,
see [Showing games with pygame and in a browser](game-interfaces.md).

### Action Functions

Action functions are the most important language feature of the `Rulebook` language. Action functions look like regular functions, except that:
* They are prefixed with `act`, instead of `fun`.
* The return type is not a return type, but instead is the `action function type`, a new type declared by the action function itself.
* `Action statements` must appear in the body of the action function.

For example, a simple action function you can write is:
```rlc
act play() -> Game:
    act set_x(Int value)
    frm x = value
    act print_x()
    print(x)
```

When the compiler encounters this action declaration, it rewrites it as a class that looks like:
```rlc
cls Game:
    Int x
    Int resume_index

    fun init():
        self.resume_index = 0
        self.x = 0

    fun set_x(Int value) {resume_index == 0}:
        self.x = value
        self.resume_index = 1

    fun print_x() {resume_index == 1}:
        print(self.x)
        resume_index = -1

    fun is_done() -> Bool:
        return self.resume_index == -1

fun play() -> Game:
    let game: Game
    return game
```

Why does it do that? Because then you can use the `play` function as follows:
```rlc
fun use_play():
    let game = play()
    game.set_x(4)
    game.print_x()
```
That is, when you were writing `play`, you expressed points of the program where the program was to be suspended, waiting for input from the invoker of `play`. In our particular example, it does not make much sense to do so. Here is a more realistic one:
```rlc
import serialization.print

# Implements a vending machine that expects
# coins to be inserted by the user
act vending_machine(frm Int target_cost) -> VendingMachine:
    while target_cost != 0:
        act insert_coin(Int coin_value) {coin_value == 1 or coin_value == 5 or coin_value == 10}
        target_cost = target_cost - coin_value

fun main() -> Int:
    let machine = vending_machine(16)
    print(can machine.insert_coin(3))  # false
    # machine.insert_coin(3)  # would crash
    print(can machine.insert_coin(1))  # true
    machine.insert_coin(1)
    machine.insert_coin(5)
    machine.insert_coin(10)
    print(machine.is_done())  # true
    return 0
```

The purpose of action functions is therefore to convert an imperative description of a procedure that requires inputs into a class that can be stopped and resumed at will.

Action functions cannot return objects; their return type is instead used to declare a new type.

### Frm and Ctx Qualifiers

Variable declarations, action statement arguments, and action function arguments can be optionally marked with the keyword `frm`.

For example:
```rlc
import serialization.print

act vending_machine(frm Int target_cost) -> VendingMachine:
    while target_cost != 0:
        act insert_coin(Int coin_value) {coin_value == 1 or coin_value == 5 or coin_value == 10}
        target_cost = target_cost - coin_value

fun main() -> Int:
    let machine = vending_machine(16)
    print(machine.target_cost)  # 16
    # print(machine.coin_value)  # does not compile
    return 0
```

When a variable marked `frm` is promoted to be a local variable, it becomes a member of the class declared by the action function, in this case, the class `VendingMachine`. If a variable is used across actions, it must be marked as `frm`. This is necessary because to be used across actions, the variable must be saved somewhere between actions invocations by the users. If you forget to mark a variable as `frm`, the compiler will prompt you to do so if you use it between actions.

You can also mark variables not used across actions as `frm`. This is useful to expose data to the caller of the action function.

`ctx` variables are different. They specify that some state of the computation needed by the action function is stored outside of the action function itself. `ctx` variables must be passed as arguments of every function call to an object that has one.

For example:
```rlc
import serialization.print

act vending_machine(ctx Int target_cost, frm Int target_cost2) -> VendingMachine:
    while target_cost != 0:
        act insert_coin(Int coin_value) {coin_value == 1 or coin_value == 5 or coin_value == 10}
        target_cost = target_cost - coin_value
        target_cost2 = target_cost

fun main() -> Int:
    let x = 16
    let y = 16
    let machine = vending_machine(x, y)
    machine.insert_coin(x, 1)
    print(x)  # 15
    print(y)  # 16
    return 0
```

Since `target_cost2` is marked `frm`, it is copied within the variable `machine`, thus modifying `target_cost2` does not change `y`. `target_cost` is marked as `ctx`, and is not saved within the class `VendingMachine`. It must be passed every time a member function of `machine` (except `is_done`) is invoked.

Context variables are very useful when combined with `subaction` statements.

### Action Statements

Action statements are used to specify the points where user information is required. The minimal syntax is as follows:
```rlc
act action_function() -> ActionFunctionType:
    ...
    act wait_to_be_called()
```

Optionally, action statements can have arguments:
```rlc
act action_function() -> ActionFunctionType:
    act callme(Int x)

fun f():
    let state = action_function()
    state.callme(1)
```

Similarly, they can have preconditions:
```rlc
act action_function() -> ActionFunctionType:
    act callme(Int x) {x != 0}

fun f():
    let state = action_function()
    print(can state.callme(0))  # false
    print(can state.callme(1))  # true
```

#### Validators

A condition of an action statement can also be a value of another type, called a validator. It holds when a function `is_valid` accepts the arguments of the action. A tool that looks for legal arguments can use the validator, instead of trying each value they can have.
```rlc
import serialization.print
import action

cls Reach:
    Int start
    Int steps

fun is_valid(Reach reach, Walk frame, Int cell) -> Bool:
    return cell > reach.start and cell <= reach.start + reach.steps

fun reach_of(Int start, Int steps) -> Reach:
    let result : Reach
    result.start = start
    result.steps = steps
    return result

@classes
act walk() -> Walk:
    frm position = 0
    while position != 10:
        act move_to(Int cell) {position != 9, reach_of(position, 3)}
        position = cell

fun main() -> Int:
    let state = walk()
    print(can state.move_to(4))  # false
    print(can state.move_to(3))  # true

    let action : WalkMoveTo
    let validators = validators_of(action, state)
    let reach = validators.first
    if reach is Reach:
        print(reach.steps)  # 3
    return 0
```

`is_valid` receives the validator, the frame of the action function that declares the action, the `ctx` variables of that action function, and the arguments of the action. It can be a template of the frame, to serve many action functions. It is an error if there is none for the type of the validator.

An action function with `@classes` has the function `validators_of`, which takes an action and what `can apply` takes after it, and returns the validators of that action. They are the ones of the action function that declares the action, also when it is reached by a `subaction`. They are in a class named after both, such as `WalkMoveToValidators`, with the fields `first`, `second`, up to `tenth`, and then `validator_11`. The type of each field is an alternative, as `Bool | Reach`: it holds `false` when the action cannot be made now, or when a condition written before the first validator is false. Conditions written after a validator do not matter to `validators_of`, so a condition that reads the arguments being looked for goes after it.

* The type is an alternative, such as `AnyWalkMoveToValidators`, when many frames used by a `subaction` give validators to the same action.
* It is the empty class `WalkNoValidators` when the action has no validators.
* `validators_of` also takes an `AnyWalkAction`. It returns a `ResumptionWalkValidators`, an alternative with one member for each group of actions, in the order of `ResumptionWalkAction`.
* `AnyWalkValidators` is an alternative of all the types that it can return for one action.

The fuzzer uses a validator to find arguments when there is a function `from_random` for it, which can read at most as many bytes as the argument takes when it is saved. See [the language tour](language_tour.md#actions-with-many-values).

### Actions Statements

Actions statements are used to express alternative actions, meaning actions that can be performed in any order. For example:
```rlc
act vending_machine(frm Int target_cost) -> VendingMachine:
    while target_cost != 0:
        actions:
            act insert_5_coin()
                target_cost = target_cost - 5
            act insert_1_coin()
                target_cost = target_cost - 1
            act insert_10_coin()
                target_cost = target_cost - 10

fun main() -> Int:
    let machine = vending_machine(20)
    machine.insert_10_coin()
    machine.insert_10_coin()
    return 0
```

Each option must start with an `act`.

### Subaction Statements

Subaction statements allow for the composition of actions. Just like regular functions can call other functions, subaction statements specify that the computation of the current action function must be suspended until the user invokes an action of the specified subaction. For example:
```rlc
act vending_machine(frm Int target_cost) -> VendingMachine:
    while target_cost != 0:
        actions:
            act insert_5_coin()
                target_cost = target_cost - 5
            act insert_1_coin()
                target_cost = target_cost - 1
            act insert_10_coin()
                target_cost = target_cost - 10

act vending_machine_times_two(Int first, frm Int second) -> VendingMachinePair:
    subaction* first_machine = vending_machine(first)
    subaction* second_machine = vending_machine(second)

fun main() -> Int:
    let machine = vending_machine_times_two(20, 2)
    machine.insert_10_coin()
    machine.insert_10_coin()
    machine.insert_1_coin()
    machine.insert_1_coin()
    return 0
```

The outer action exposes the first machine’s choices until that machine finishes. The next call then goes to the second machine. Its initial cost is marked `frm` because it is needed after the first machine has suspended execution.

### Forwarding context

Use `subaction*(first)` to pass a context argument to each resumed action. Both machines below draw from the same balance.

```rlc
act vending_machine(ctx Int target_cost) -> VendingMachine:
    while target_cost != 0:
        actions:
            act insert_5_coin()
                target_cost = target_cost - 5
            act insert_1_coin()
                target_cost = target_cost - 1
            act insert_10_coin()
                target_cost = target_cost - 10

act vending_machine_times_two(frm Int first) -> VendingMachinePair:
    subaction*(first) first_machine = vending_machine(first)
    subaction*(first) second_machine = vending_machine(first)

fun main() -> Int:
    let state = vending_machine_times_two(10)
    state.insert_5_coin()
    state.insert_5_coin()
    if state.is_done():
        return 0
    return 1
```

After two five-unit coins, `first` is zero. The second machine starts with that balance and immediately finishes. The caller only supplies the coins. The outer action passes its stored balance to each inner action.

#### Alternative subaction statement

An alternative can hold one of several action frames. Here the first decision selects a game. Only that game’s actions are then available.

```rlc
act tic_tac_toe() -> TicTacToe:
    act mark()

act chess() -> Chess:
    act move()

act play() -> Game:
    frm game : TicTacToe | Chess
    act play_chess(Bool do_it)
    if do_it:
        game = chess()
    else:
        game = tic_tac_toe()
    subaction* game

fun main() -> Int:
    let state = play()
    state.play_chess(true)
    if can state.mark():
        return 1
    state.move()
    return 0
```

#### Subaction statements on multiple values

To let the caller advance either game, keep both frames and list them in one `subaction*` statement. The outer action waits until both games finish.

```rlc
act tic_tac_toe() -> TicTacToe:
    act mark()

act chess() -> Chess:
    act move()

act play() -> Game:
    frm first = tic_tac_toe()
    frm second = chess()
    subaction* first, second

fun main() -> Int:
    let state = play()
    state.move()
    if state.is_done() or !can state.mark():
        return 1
    state.mark()
    if state.is_done():
        return 0
    return 1
```

The frames must have different types. Two frames of the same type wait for the same actions, so `state.move()` would not tell which one to advance. Listing them is an error.

### Template Action Functions

An action function can have template parameters, which can only be types. Each copy of it is declared by a line that gives a name to the action function, and one to its frame:

```rlc
act pick() -> Pick:
    act choose(Int card)

act<T> round(frm T phase) -> Round:
    subaction* phase
    act skip()

act pick_round -> PickRound = round<Pick>

act test_round -> TestRound = round<Int>

fun<T> finish(Round<T> round):
    round.skip()

fun main() -> Int:
    let real = pick_round(pick())
    real.choose(3)
    finish(real)
    let test = test_round(0)
    finish(test)
    if real.is_done() and test.is_done():
        return 0
    return 1
```

`pick_round(x)` and `round<Pick>(x)` call the same function, and `PickRound` and `Round<Pick>` are the same type. Wrappers, and the classes declared by `@classes`, only use the names of the line: `PickRound`, `PickRoundSkip`, `AnyPickRoundAction`. `@classes` is written before that line, not before the template.

* Using `round<Bool>` or `Round<Bool>` without a line that declares it is an error, also when a template does it. Declaring it twice is an error too.
* The template is checked once for every `T`, even if it has no copies. It cannot name its own classes, such as `PickRoundSkip`.
* In a template, `subaction` and `subaction*` accept any expression whose type depends on a template parameter. If in a copy it is not an action, as the `Int` of `test_round`, it is evaluated once and execution carries on. This way a test can replace a part of a game with nothing.
* What depends on the arguments is checked at the line of each copy. It is an error if two actions clash, if the frames of a `subaction*` have the same type, if the forwarded context does not fit, or if the copy has no actions at all. There is a warning if a loop of the copy has lost all its actions, since it may never end.

### Context Variables in Subaction Statements

Use `subaction` without the star to forward a single step. This example alternates between two independent balances. The outer frame keeps each machine and its balance across calls.

```rlc
act vending_machine(ctx Int target_cost) -> VendingMachine:
    while target_cost > 0:
        act insert_1_coin()
        target_cost = target_cost - 1

act vending_machine_pair(frm Int first, frm Int second) -> VendingMachinePair:
    frm left = vending_machine(first)
    frm right = vending_machine(second)
    while !left.is_done() or !right.is_done():
        if !left.is_done():
            subaction(first) left
        if !right.is_done():
            subaction(second) right

fun main() -> Int:
    let state = vending_machine_pair(2, 1)
    state.insert_1_coin()  # left
    state.insert_1_coin()  # right
    state.insert_1_coin()  # left
    if state.is_done():
        return 0
    return 1
```

### Return Statements

Functions with a return type must include at least one return statement, and such a return statement must have an expression, as shown in the following snippet:

```rlc
fun sum(Int first, Int second) -> Int:
  return first + second
```

The expression in the return statement must have the same type as the function signature. When a return statement is encountered, the execution of the function immediately terminates, and statements that follow the return statement are not executed.

### If Statements

If statements can either include an else-branch or not. Here is the syntax for if statements without an else-branch:

```rlc
if bool_returning_expression():
  some_call1()
  some_call2()
some_call3()
```

The true-branch (e.g., `some_call1()` and `some_call2()`) is executed if and only if the condition expression evaluates to true (`bool_returning_expression()`).

If statements with an else-branch follow this syntax:

```rlc
if bool_returning_expression():
  some_call1()
  some_call2()
else:
  some_call3()
```

The else-branch is executed only if the true-branch is not.

### While Statements

While statements follow this syntax:

```rlc
while bool_returning_expression():
    call1()
    call2()
call3()
```

The body of the while loop keeps being executed until the condition expression (`bool_returning_expression` in the example) evaluates to false.

#### Break Statements

When a break statement is encountered, control flow jumps to the statement following the nearest while statement. For example, the following code prints `1` but not `0`:

```rlc
let x = 0
while x != 2:
    while x != 2:
        if x == 0:
            break
        else:
            print(x)
    x = x + 1
```

#### Continue Statements

When a continue statement is encountered, control flow jumps to the statement following the nearest while statement. For example, the following code prints `2` but not `1`:

```rlc
let x = 0
while x != 2:
    while x != 2:
        x = x + 1
        if x == 1:
            continue
        else:
            print(x)
```

### Using Statements

Type aliases can be introduced with the use of alias statements. For example:

```rlc
fun main() -> Int:
    using T = type(6)
    let asd : T
    asd = 10
    return asd - 10
```

Using statements can be used both at the function scope or at the global scope. Aliases introduced this way do not generate a new type; instead, they simply redirect all uses of the alias type to the aliased type.

A global alias, or the pattern of a `map` rule, can name a type generated by an action, such as `using Orders = Row<GameShoot, GamePassTurn>`. It is resolved after actions are type checked, so class fields and actions cannot use that alias.

Aliases offer the following syntax as well, which deduces the aliased type from the expression appearing inside the `type()` clause:

```rlc
using T = type(6)
```

### Declaration Statements

In RL, there are two flavors of declaration statements and three types of storage qualifiers. The simplest declaration statement is an assign declaration statement, in the form:

```rlc
let x = exp()
```

This deduces the type of `x` from the expression `exp()`, and removes a reference qualifier from the type if there is any, making a copy of `exp()` result if it was a reference.

Alternatively, declaration statements can be construction declaration statements, in the form:

```rlc
let x : Int
```

Construction declaration statements allocate a variable of the type specified after the colon and initialize them by invoking the member function `init` on them.

### Reference Declaration Statements

Instead of declaring a variable with the keyword `let`, `ref` can be used instead:

```rlc
ref x = ref_returning_exp()
```

In this case, `x` is not a new variable but a reference to the variable returned by `ref_returning_exp()`.

### Frame Declaration Statements

These special declaration statements are explained in the action function section.

### Destruction of Local Variables

When a local variable goes out of scope, the compiler calls `drop` on its value. A reference does not own the value it refers to.

### Call Expressions

A free function call supplies its arguments in declaration order.
A member call such as `counter.read()` supplies the receiver as
`self`. The compiler uses argument types to resolve overloads and
deduce template parameters. A call to a function without a result
can stand alone as a statement.

```rlc
cls Counter:
    Int value

    fun read() -> Int:
        return self.value

    fun entry() -> ref Int:
        return self.value

fun increment(Int n):
    n = n + 1

fun main() -> Int:
    let counter : Counter
    counter.value = 4
    let snapshot = counter.read()
    ref current = counter.entry()
    increment(current)
    if snapshot == 4:
        return counter.read() - 5
    return 1
```

Here `snapshot` keeps the value returned by `read`. The declaration
`ref current` binds to the storage returned by `entry`, so changing
the parameter of `increment` changes `counter.value`. The referenced
storage must remain valid for every use of `current`.

A [compile-time function](#compile-time-functions) can also produce a
type. In `let data : storage(Bool[4])`, the compiler evaluates the
call to determine the declared type. In an expression such as
`static_print(type storage(Bool[4]))`, the `type` keyword makes the
type interpretation explicit.
