# The file ends after the ', without a new line
# RUN: %python -c "open(r'%t.rl', 'w').write(open(r'%s').read().rstrip())"
# RUN: rlc-lsp --annotated %t.rl -i %stdlib | FileCheck %s
# CHECK: `let letter = '` error: empty expression

fun main() -> Int:
    let letter = '
