# RUN: rlc %s -o %t -i %stdlib --expect-fail --print-ir-on-failure=false 2>&1 | FileCheck %s

fun view(type<Int> T) -> type:
    return Float

fun main() -> Int:
    # CHECK: no matching type overload for view(Bool)
    static_print(view(Bool))
    return 0
