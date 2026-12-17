# RUN: rlc %s -o %t -i %stdlib --godot
# RUN: FileCheck %s --input-file %t --implicit-check-not=RLC_LIMIT --implicit-check-not=RLC_can_LIMIT

# Globals are not functions, so the wrapper declares no method for them.
# CHECK: RLC_example_add
const LIMIT = 3

fun example_add(Int x, Int y) -> Int:
    return x + y

