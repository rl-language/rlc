# What a program needs to be callable from outside, said by the program itself.

# Keeps every function named `name` callable from outside the compiled program,
# although `--export-only` does not name it. It only has an effect in a program
# that rlc interprets while it compiles it, with `--interpret-output`. There, a
# generator of source code says which functions the code it writes calls:
#
#     export_always("score")
fun export_always(StringLiteral name):
    return
