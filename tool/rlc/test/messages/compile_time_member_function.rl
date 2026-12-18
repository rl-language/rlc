# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls A:
  Int x
  # CHECK: 6:3: error: compile time functions cannot be member functions
  fun storage(type T) -> type:
    return T

fun main() -> Int:
  return 0
