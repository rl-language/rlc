# RUN: not rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s

# CHECK-NOT: :0:0:
# CHECK: [[#@LINE+1]]:1: error: No known trait named Missing
cls<Missing T> Handler:
    T value

fun main() -> Int:
    return 0
# CHECK-NOT: :0:0:
