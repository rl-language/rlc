# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Visit:
  type last
  # CHECK: 6:3: error: compile time functions cannot be member functions
  fun clear():
    self.last = Int

fun main() -> Int:
  return 0
