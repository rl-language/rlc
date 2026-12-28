# RUN: split-file %s %t
# RUN: rlc-lsp --annotated %t/pattern.rl -i %stdlib | FileCheck %t/pattern.rl
# RUN: rlc-lsp --annotated %t/declaration.rl -i %stdlib | FileCheck %t/declaration.rl
# RUN: rlc-lsp --annotated %t/function.rl -i %stdlib | FileCheck %t/function.rl

# The fields that can follow a path, while it is being written.

#--- pattern.rl
cls Leaf:
    Int health

cls Board:
    Leaf[3][2] slots
    Leaf one

map kinds:
    # CHECK: error: Unexpected token: 'Dot'
    Board.
    #     ^ completion
    # CHECK-NEXT: completion
    # CHECK-NEXT: slots Leaf[3][2]
    # CHECK-NEXT: one Leaf
    # CHECK-NOT: {{.}}

#--- declaration.rl
cls Leaf:
    Int health

cls<T> Box:
    T[3] items

fun main() -> Int:
    let x : Box<Leaf>.items[Int].
    #                            ^ completion
    # CHECK: error: Unexpected token: 'Dot'
    # CHECK: completion
    # CHECK-NEXT: health Int
    # CHECK-NOT: {{.}}

#--- function.rl
# this used to stop the server
# CHECK: error: Unexpected token: 'Newline', expected 'Identifier'
fun view(type<Float> T) ->
