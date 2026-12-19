# Format strings and generators (design, not implemented)

This note records the design agreed for multi-line format strings and for
generators built on top of them. The main use is generating wrappers for
other languages from Rulebook types.

## Format strings

A format string starts with `"""` and ends with the next `"""`. It can span
several lines. Ordinary `"..."` strings keep their current meaning, so
existing code is not affected and the lexer knows exactly where a format
string begins and ends.

### Leader character

The character right after the opening `"""`, on the same line, is the
leader that starts every directive in the string. Without one the leader is
`@`. A language whose generated code uses `@`, such as Python decorators,
can pick another leader:

```
"""$
@dataclass
class $type_name(T):
"""
```

The leader written twice, as in `@@`, is the literal character.

### Margin

The column of the closing `"""` is the margin:

* that much indentation is removed from every line;
* a line indented less than the margin is an error;
* the newline right after the opening `"""` and the one right before the
  closing `"""` are dropped.

So the text does not depend on how deep the surrounding code is nested, and
the formatter can move the string without changing its value.

### Inserting values

* `@name` inserts a variable.
* `@f(args)` calls `f` and inserts its result.
* The short form is a name followed by any chain of `.field`, `(args)` and
  `[index]`. The first character that does not continue the chain ends it:
  in `@name = None` the value is `name`, and in `see @name.` the final `.`
  is text because no name follows it.
* `@(expr)` inserts any other expression.

Values are inserted through the existing `append_to_string` trait, so
anything printable works. When an inserted value spans several lines, every
line after the first is indented to the column of the leader, so nested
generators compose.

### Blocks

`@if cond:`, `@elif cond:`, `@else:` and `@for x in xs:` at the start of a
line open a block. Only the regular `for` over a list is supported for now.

* A directive line produces no output, not even its newline.
* Its body is the lines after it that are indented deeper than the
  directive. The body ends at the first non-blank line indented the same or
  less, or at the closing `"""`.
* The body's extra indentation is removed: the first body line sets how
  much, and every body line loses that amount. The body's output therefore
  sits at the column of the directive. A body line indented less than the
  first one is an error.
* `@elif` and `@else` must be at the same column as their `@if`.
* The name bound by `@for` is visible only inside its body. Conditions and
  loop lists can use everything around them: function arguments and the
  variables of enclosing `@for`s.

The indentation of the output comes only from the text, never from how deep
directives are nested.

Example:

```
gen py_class(type T):
    """
    class @type_name(T):
        @for name in field_names(T):
            @name = None
        @if field_count(T) == 0:
            pass
    """
```

gives, for a class `Point` with fields `x` and `y`:

```
class Point:
    x = None
    y = None
```

and for a class without fields:

```
class Empty:
    pass
```

Separators, as in comma separated parameter lists, use a `join` function.
It does not exist in the standard library yet and has to be added to
`stdlib/string.rl`.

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
while the program runs.

## IR

One new operation. `rlc.format_string` has a single region without a
terminator, whose block argument `%out` is the string being built, and its
result is `%out` once the region has run. It keeps the leader and the raw
source text of the string so that the formatter prints it exactly as
written, as it already does for written types and compile time calls.

The parser fills the region with ordinary operations:

* each piece of text, after the margin and block rules, becomes a constant
  appended with `append_to_string(text, out)`;
* each inserted value is appended with `append_to_string(value, out)`, or,
  when it is inserted at a column greater than zero, with a library function
  that indents the lines after the first, such as
  `append_indented(value, out, column)`;
* `@if` and `@for` become the existing `if` and `for` operations, so type
  checking, scoping and lowering already work for them.

```
%s = rlc.format_string "@" raw("...") (%out : String) {
  %t0 = rlc.constant "class "
  rlc.call @append_to_string(%t0, %out)
  %0 = rlc.call @type_name(%T)
  rlc.call @append_to_string(%0, %out)
  %t1 = rlc.constant ":\n"
  rlc.call @append_to_string(%t1, %out)
  rlc.for "name" {
    %1 = rlc.call @field_names(%T)
    rlc.yield %1
  } body(%name) {
    %t2 = rlc.constant "    "
    rlc.call @append_to_string(%t2, %out)
    rlc.call @append_to_string(%name, %out)
    %t3 = rlc.constant " = None\n"
    rlc.call @append_to_string(%t3, %out)
  }
}
```

Type checking only resolves the calls. After formatting, around where
compile time functions are stripped today, a pass declares a `String`,
inlines the region and replaces `%out` with it. From there the code is
ordinary, so run time code and the interpreter need nothing new.

## Order of work

Each step is usable and tested on its own:

1. `"""` strings with the margin rule and value insertion, at run time:
   lexer, parser, type checking, lowering, formatter and formatter tests.
2. `@if`, `@elif`, `@else` and `@for` blocks.
3. `join` in the standard library.
4. `gen`.
5. Calling generators at compile time, which needs the interpreter to run
   right after type checking (below).

Steps 1 to 4 do not depend on the interpreter.

## Related plan: the interpreter after type checking

Compile time functions and the interpreter are to be the same thing, running
right after type checking. The preparatory refactors are done:
`Lifecycle.hpp` (how values are initialized, copied and destroyed),
`Lifetimes.hpp` (where owned values die), `FunctionTypeChecker` (one entry
point for checking a function body) and
`OverloadResolver::deduceInstantiation` (the template mapping of a frame).

Stages:

1. Interpret non-template code before lowering: constructs, assignments,
   loops and preconditions.
2. Destruction at the end points given by `LifetimeAnalysis`.
3. Templates and traits, with one type substitution per frame.
4. Run `--interpret` right after type checking and remove the late path.

Action functions stay unsupported by the interpreter for now.

Merging `CompileTimeFunctionOp` into `FunctionOp` is postponed. Compile time
functions survive until template instantiation today, so a merge would need
a guard in every pass that visits functions before then. It becomes a small
change once compile time bodies are checked like normal functions and
compile time functions are dropped right after type checking, which may
require instantiating templates earlier. The formatter is unaffected by
evaluation as long as evaluation only changes checked types and value
attributes, never the written types or the calls.
