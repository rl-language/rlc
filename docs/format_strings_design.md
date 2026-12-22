# Format strings and generators

See the [language reference](sphinx_doc/language-reference.md) for current syntax and the [interface guide](pygame_ui.md) for examples in a complete generator.

This note records the design of multi-line format strings and of the
generators built on top of them. Both are implemented; the tests are in
`tool/rlc/test/format_strings` and `tool/rlc/test/format_ui_tic_tac_toe.rl`,
which generates a Python user interface for the game of
`tool/rlc/test/tic_tac_toe.rl`.

The goal is a two stage pipeline run by the interpreter: derive, from the
types that describe a simulation, a description of something else (for
example how to render each part in a user interface), then write that
description to a file, such as Python code. The first stage uses ordinary
functions, selected by overload resolution on the types they receive. Format
strings and generators are the second stage, and the subject of this note.

## Format strings

A format string starts with `"""` and ends at the first line that starts
with `"""` after its indentation. Ordinary `"..."` strings keep their
current meaning, so existing code is not affected and the lexer knows exactly
where a format string begins and ends.

* The opening `"""` is followed, on the same line, only by the optional
  leader (below) and the end of the line.
* The closing `"""` is the first thing on its line after indentation; the
  rest of the line is ordinary code, as in `""")`.
* The text is raw: backslashes have no special meaning.

### Leader character

The character right after the opening `"""` is the leader that starts every
directive in the string. Without one the leader is `@`. The leader is one of
`@`, `$`, `?` and `` ` ``: characters that never appear inside an
expression, so the end of an inserted expression is never ambiguous. A
language whose generated code uses `@`, such as Python decorators, picks
another one:

```
"""$
@dataclass
class $type_name$:
"""
```

Two sequences produce literal text:

* the leader written twice, as in `@@`, is the leader itself;
* the leader followed by `"`, as in `@"`, is a `"`. A text line that starts
  with `"""` would close the string, so `@"""` writes one, which Python
  docstrings need.

Because `@"` is a quote, an inserted expression that starts with a string
literal needs a space after the leader: `@ "text"@`.

### Margin

The column of the closing `"""` is the margin:

* that much indentation is removed from every line;
* a non-empty line indented less than the margin is an error;
* a blank line must be empty: whitespace on it is an error;
* mixing tabs and spaces in the indentation of a format string is an error;
* the newline right after the opening `"""` is dropped. The final newline is
  handled at the end (see Trailing newline).

So the text does not depend on how deep the surrounding code is nested, and
the formatter can move the string without changing its value.

### Inserting values

`@expr@` inserts the value of any expression. The closing leader is
required: with an optional one, `@a@b` could be `a` followed by `@b`, or `a`
followed by the text `b`. Any expression is allowed, as in `@x + y@`, and
literal text can follow it directly, as in `def @name@(self):`. While looking
for the closing leader the lexer skips string literals, so
`@join(xs, "@")@` works.

Values are inserted with `insert_formatted(value, out)`, a library function
used only by format strings:

* `String` and `StringLiteral` are inserted as they are, without quotes;
* a type can choose its own text by implementing the `Formattable` trait;
* every other value falls back to `append_to_string`: `Int` gives `3`,
  `Bool` gives `true`, a `Vector` gives `[...]`.

`append_to_string` is not used directly because it serializes: it quotes
strings so that `["a, b"]` and `["a", "b"]` print differently. Inside a
format string that would quote every name and, since generators return
`String`, quote the result of every nested generator once more. The quoted
form is still available as `@to_string(name)@`.

```
trait<T> Formattable:
    fun append_formatted(T value, String out)
```

### Multi-line values

When an inserted value spans several lines, every line after the first is
indented so it lines up with where the value started. The indentation is
computed when the string is built, not by the parser: in `@name@ = @body@`
the column of `body` depends on the length of `name`.

`insert_formatted` formats the value into a temporary string. If the text
has no newline it is appended as is. Otherwise the indentation is the text
already on the current line of `out`, after the last newline, with every
character except tabs replaced by a space, and it is added after each newline
of the value, except:

* on empty lines, so the output has no trailing whitespace;
* after a newline that ends the value.

A value inserted at the start of a line gets no indentation, because the
current line is empty.

### Blocks

A line that holds only a directive opens, continues or closes a block:

```
@if cond:
@else if cond:
@else:
@for x in xs:
@for name, field of value:
@end
```

`@for` takes the two forms of the `for` statement. `@for x in xs:` iterates
over a list. `@for name, field of value:` iterates over the fields of a
class, or the members of an alternative, with the same rules as the
statement: one variable for each value after `of`, and optionally a first
one that holds the name of the field as a `StringLiteral`. Several values
are iterated together, as in `@for a, b of left, right:`. The body is
checked for the type of each field, so it can call a generator chosen by
that type or test it with `@if field is Point:`.

* A directive line produces no output, not even its newline.
* A block runs from its directive to the matching `@else if`, `@else` or
  `@end`. Every `@if` and `@for` is closed by one `@end`. Blank lines inside
  a block belong to it.
* `@else if`, `@else` and `@end` must be at the same column as their `@if`
  or `@for`.
* The body's extra indentation is removed: the first non-blank body line
  sets how much, and every body line loses that amount. The body's output
  therefore sits at the column of the directive. The body can also be
  written at the column of the directive. A body line indented less than
  the first one, or a first body line indented less than the directive, is
  an error.
* Blocks cannot be written on one line.
* The names bound by `@for` are visible only inside its body. Conditions and
  loop lists can use everything around them: function arguments and the
  variables of enclosing `@for`s.

The indentation of the output comes only from the text, never from how deep
directives are nested.

Separators, as in comma separated parameter lists, use
`join(values, separator)` from `stdlib/string.rl`, which writes the elements
of a vector or an array as format strings insert them.

### Trailing newline

Every line of text produces its newline, including the last line before the
closing `"""`. When the string is complete, one trailing newline is removed
if there is one. A format string therefore never ends with a newline unless
it ends with an empty line: a string of one blank line is empty, one of two
blank lines is a newline. When the string ends with text the parser drops
the newline itself; when it ends with a block the string calls
`drop_trailing_newline` once it is built.

Removing it from the source text instead would not work: when the last line
is `@end` the newline that would be dropped belongs to the `@end` line, which
produces nothing, while the last line of the body keeps its own. The result
would end with a newline or not depending on whether the source ends in text
or in `@end`, and callers would get a stray blank line, or text pushed to the
next line in `@f(x)@.something`, depending on how `f` is written inside.

## Generators

`gen` is syntactic sugar for a function that returns a format string:

```
gen f(args):
    """
    whatever
    """
```

means

```
fun f(args) -> String:
    return """
        whatever
        """
```

The result is a `String`, not a `StringLiteral`, because the text is built
while the program runs. Template parameters are written as for `fun`, and a
`gen` can be a member function. Its body must be a single format string.

Generators are selected like any other function, by overload resolution on
their arguments, so each kind of value gets its own text:

```
gen<Int min, Int max> ui(BInt<min, max> value):
    """
    Text(width=@max@)
    """

gen ui(Board board):
    """
    Grid(
        rows=3,
        cells=[
            @for cell in board.cells:
            @ui(cell)@,
            @end
        ],
    )
    """
```

Nested generators compose like any other call: their result is inserted
without quotes, lined up with where it is inserted, and never ends with a
newline.

A template generator calls generators on its template parameters through a
trait, as any template function does:

```
trait<T> PythonElement:
    fun py(T element, String name) -> String

gen<PythonElement T> py(Grid<T> grid, String name):
    """
    class @name@:
        @py(grid.cell, "Cell"s)@
    """
```

## IR

One new operation, `rlc.format_string`, an expression with a single region.
It keeps the leader and the source text of the string without its margin so
that the formatter prints it as written. The formatter puts the text one
level deeper than the statement that holds the string, and in a `gen` at the
level of the opening `"""`; the margin moves with the closing `"""`, so the
value does not change.

The parser (`lib/parser/src/FormatString.cpp`) fills the region with
ordinary statements:

* the declaration of the string being built, a `String` named `$format_N`;
* each piece of text, after the margin and block rules, becomes a literal
  appended with `append_to_string(text, out)`;
* each inserted value is appended with `insert_formatted(value, out)`; the
  inserted expressions are parsed by a parser that reads the text of the
  expression, with locations pointing into the format string;
* `@if` and `@for` become the existing `if` and `for` statements, so type
  checking, scoping and lowering already work for them;
* `drop_trailing_newline(out)` when the string ends with a block;
* a yield of the string.

```
%s = rlc.format_string "@" "class @name@:..." {
  %out = rlc.decl "$format_0" { rlc.construct String }
  rlc.exp { rlc.call @append_to_string("class ", %out) }
  rlc.exp { rlc.call @insert_formatted(%name, %out) }
  rlc.exp { rlc.call @append_to_string(":\n", %out) }
  rlc.for "field" {
    rlc.yield %fields
  } body {
    rlc.exp { rlc.call @append_to_string("    ", %out) }
    rlc.exp { rlc.call @insert_formatted(rlc.call @py_field(%field), %out) }
    rlc.exp { rlc.call @append_to_string("\n", %out) }
  }
  rlc.exp { rlc.call @drop_trailing_newline(%out) }
  rlc.yield %out
}
```

Type checking checks the region in its own scope and gives the operation the
type of the yielded string. Right after type checking, once the formatter no
longer needs the source text, `LowerFormatStringsPass` turns the format
string into an `rlc.expression_block` with the same region. An expression
block is an expression whose value is built by statements, and it stays an
expression until control flow is lowered, so its region runs where the
format string is written, each time it is evaluated: in the condition of a
`while` loop on every iteration, on the right of `and` and `or` only when
that side runs, and between the arguments written before and after it.

* The interpreter runs the region and binds the result to the value it
  yields.
* The value declared in the region is not destroyed there, because the
  region yields it. The result of the operation owns it, as the result of a
  call owns its value: it is destroyed at the end of the enclosing
  expression, or owned by the variable or return that uses it.
* `LowerToCf` inlines the region where the operation is and replaces the
  result with the yielded value, which is declared in the first block of
  the region and so dominates the code that follows.

Lists of values that are not primitive types become expression blocks too
(see below).

## Running a generator

`--interpret=name` runs the function `name` instead of `main`. When it
returns a `String`, the string is written to the output file after what the
function printed, so

```
rlc game.rl --interpret=emit -o game_ui.py
```

produces the file. The name is attached with `=` because a plain
`--interpret` followed by the input file, as in `rlc --interpret game.rl`,
keeps working.

The first stage builds its tree from the types of the program, action types
included: `let game : Game` gives a default game whose fields, such as
`game.board`, select the overloads that describe them. Running actions in
the interpreter is still unsupported.

Lists of values that are not primitive types, such as `[" "s, "X"s]`, are
supported: they become an expression block where the list is written, which
declares the array, fills it by assignment and yields it. The temporaries of
the elements are destroyed at the end of the block, once copied. `to_vector(list)` in `collections/vector.rl` turns a list
into a `Vector`.

## The interpreter after type checking

Compile time functions and the interpreter are the same thing: `--interpret`
runs the program right after type checking. The interpreter applies the
rules of `Lifecycle.hpp` (how values are initialized, copied and destroyed),
destroys values at the end points of `Lifetimes.hpp`, checks preconditions on
every call and runs template functions and trait calls with one type
substitution per frame, deduced by `OverloadResolver::deduceInstantiation`.
Compile time functions keep their own rules when a program calls them.

Action functions stay unsupported by the interpreter for now.

Merging `CompileTimeFunctionOp` into `FunctionOp` is postponed. Compile time
functions survive until template instantiation today, so a merge would need
a guard in every pass that visits functions before then. It becomes a small
change once compile time bodies are checked like normal functions and
compile time functions are dropped right after type checking, which may
require instantiating templates earlier. The formatter is unaffected by
evaluation as long as evaluation only changes checked types and value
attributes, never the written types or the calls.
