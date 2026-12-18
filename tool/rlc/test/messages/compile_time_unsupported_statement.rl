# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# loops over the fields of values are not compile time loops
fun count(type T) -> Int:
  let total = 0
  # CHECK: 7:3: error: this cannot be used in a compile time function
  for name, F of T:
    total = total + 1
  # CHECK: remark: compile time functions can only contain variables, assignments, if statements, while loops, for loops over lists, break, continue
  return total

fun main() -> Int:
  return 0
