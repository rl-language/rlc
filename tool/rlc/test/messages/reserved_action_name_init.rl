# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# CHECK: 4:1: error: Actions cannot be called init, that is a reserved name, use a different one
act init() -> Game:
  act pick(Bool flag)

fun main() -> Int:
  return 0
