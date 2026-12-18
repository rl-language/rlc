# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun count(type T) -> Int:
  let total = 0
  while total < 10:
    total = total + 1
    # CHECK: 8:5: error: this cannot be used in a compile time function
    break
  # CHECK: remark: compile time functions can only contain variables, assignments, if statements, while loops
  return total

fun main() -> Int:
  return 0
