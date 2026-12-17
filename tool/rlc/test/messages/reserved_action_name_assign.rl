# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# CHECK: 4:1: error: Actions cannot be called assign, that is a reserved name, use a different one
act assign() -> Game:
  act pick(Bool flag)

fun main() -> Int:
  return 0
