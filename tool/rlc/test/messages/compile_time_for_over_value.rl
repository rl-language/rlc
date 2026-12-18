# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun count(type T, Int n) -> Int:
  let total = 0
  # CHECK: 6:9: error: compile time functions can only iterate over lists, such as field_types(T), but this is an Int
  for F in n:
    total = total + 1
  return total

fun main() -> Int:
  return 0
