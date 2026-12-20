# Format strings and generators (design, not implemented)

This note records the design agreed for multi-line format strings and for
generators built on top of them.

The goal is a two stage pipeline run by the interpreter: derive, from the
types that describe a simulation, a description of something else (for
example how to render each part in a user interface), then write that
description to a file, such as Python code. The first stage uses ordinary
functions, selected by overload resolution on the types they receive. Format
strings and generators are the second stage, and the subject of this note.

## Format strings

A format string starts with `"""` and ends with the next `"""`. Ordinary
`"..."` strings keep their current meaning, so existing code is not affected
and the lexer knows exactly where a format string begins and ends.

* The opening `"""` is followed, on the same line, only by the optional
  leader (below) and the end of the line.
* The closing `"""` stands alone on its line, after indentation.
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
* the leader followed by `"`, as in `@"`, is a `"`. The escape is handled
  before the lexer looks for the closing `"""`, so `@"""` produces `"""`,
  which Python docstrings need.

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
@end
```

Only the regular `for` over a list is supported for now.

* A directive line produces no output, not even its newline.
* A block runs from its directive to the matching `@else if`, `@else` or
  `@end`. Every `@if` and `@for` is closed by one `@end`. Blank lines inside
  a block belong to it.
* `@else if`, `@else` and `@end` must be at the same column as their `@if`
  or `@for`.
* The body's extra indentation is removed: the first non-blank body line
  sets how much, and every body line loses that amount. The body's output
  therefore sits at the column of the directive. A body line indented less
  than the first one is an error.
* Blocks cannot be written on one line.
* The name bound by `@for` is visible only inside its body. Conditions and
  loop lists can use everything around them: function arguments and the
  variables of enclosing `@for`s.

The indentation of the output comes only from the text, never from how deep
directives are nested.

Separators, as in comma separated parameter lists, use a `join` function.
It does not exist in the standard library yet and has to be added to
`stdlib/string.rl`.

### Trailing newline

Every line of text produces its newline, including the last line before the
closing `"""`. When the string is complete, one trailing newline is removed
if there is one. A format string therefore never ends with a newline unless
it ends with an empty line.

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
while the program runs. Template parameters are written as for `fun`.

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

## IR

One new operation. `rlc.format_string` has a single region without a
terminator, whose block argument `%out` is the string being built, and its
result is `%out` once the region has run. It keeps the leader and the raw
source text of the string so that the formatter prints it as written, as it
already does for written types and compile time calls. When the formatter
changes the indentation of the surrounding code it shifts every line of the
string except the opening one by the same amount; the margin moves with the
closing `"""`, so the value does not change.

The parser fills the region with ordinary operations:

* each piece of text, after the margin and block rules, becomes a constant
  appended with `append_to_string(text, out)`;
* each inserted value is appended with `insert_formatted(value, out)`;
* `@if` and `@for` become the existing `if` and `for` operations, so type
  checking, scoping and lowering already work for them;
* the last operation removes one trailing newline from `%out`.

```
%s = rlc.format_string "@" raw("...") (%out : String) {
  %t0 = rlc.constant "class "
  rlc.call @append_to_string(%t0, %out)
  rlc.call @insert_formatted(%name, %out)
  %t1 = rlc.constant ":\n"
  rlc.call @append_to_string(%t1, %out)
  rlc.for "field" {
    rlc.yield %fields
  } body(%field) {
    %t2 = rlc.constant "    "
    rlc.call @append_to_string(%t2, %out)
    %0 = rlc.call @py_field(%field)
    rlc.call @insert_formatted(%0, %out)
    %t3 = rlc.constant "\n"
    rlc.call @append_to_string(%t3, %out)
  }
  rlc.call @drop_trailing_newline(%out)
}
```

Type checking only resolves the calls. Right after type checking, before
the interpreter runs, a pass declares a `String`, inlines the region and
replaces `%out` with it. From there the code is ordinary, so the interpreter
and compiled code need nothing new.

## Order of work

Each step is usable and tested on its own:

1. `"""` strings with the margin rule and `@expr@` insertion through
   `insert_formatted`: lexer, parser, type checking, expansion, formatter and
   formatter tests.
2. `@if`, `@else if`, `@else`, `@for` and `@end` blocks, and the trailing
   newline rule.
3. `join` in the standard library.
4. `gen`.
5. `--interpret <function>`: run the named function instead of `main` and,
   when it returns a `String`, write it to the output file, so that
   `rlc game.rl --interpret emit -o game_ui.py` produces the file.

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
