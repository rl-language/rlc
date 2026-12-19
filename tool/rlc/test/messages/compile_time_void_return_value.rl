# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun reset(type T, Int n):
  # CHECK: 5:3: error: compile time function reset must return nothing
  return 3

fun main() -> Int:
  return 0
