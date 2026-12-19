# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun reset(type T, Int n):
  n = 0

fun main() -> Int:
  # CHECK: 8:8: error: compile time function reset returns nothing, it can only be called inside compile time functions
  reset(Int, 3)
  return 0
