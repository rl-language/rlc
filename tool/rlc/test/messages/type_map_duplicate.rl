# RUN: rlc %s -o %t -i %stdlib --expect-fail --print-ir-on-failure=false 2>&1 | FileCheck %s

map view:
    Int, Float -> Bool

# CHECK: Multiple definitions of compile time function view
# CHECK: Previous definition here
fun view(type<Float> T) -> type:
    return Int
