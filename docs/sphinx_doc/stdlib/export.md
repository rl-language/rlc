# export

What a program needs to be callable from outside, said by the program itself.

```rlc
import export
```

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/export.rl)

## Functions

```rlc
fun export_always(StringLiteral name)
```

Keeps every function named `name` callable from outside the compiled program,
although `--export-only` does not name it. It only has an effect in a program
that rlc interprets while it compiles it, with `--interpret-output`. There, a
generator of source code says which functions the code it writes calls:

**Example:**

```rl
export_always("score")
```
