# RUN: rlc-lsp --annotated %s -i %stdlib | FileCheck %s

fun apply_to((Int -> Int) f, Int x) -> Int:
    return f(x)
    #      ^ definition
    # CHECK: definition
    # CHECK-NEXT: 3:27 `fun apply_to((Int -> Int) f, Int x) -> Int:`
    #      ^ hover
    # CHECK-NEXT: hover
    # CHECK-NEXT: (Int) -> Int
