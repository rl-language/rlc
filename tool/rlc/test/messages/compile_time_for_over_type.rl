# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun count(type T) -> Int:
  let total = 0
  # CHECK: 6:9: error: compile time functions can only iterate over lists, but this is a type, iterate over field_types or alternative_types instead
  for F in T:
    total = total + 1
  return total

fun main() -> Int:
  return 0
