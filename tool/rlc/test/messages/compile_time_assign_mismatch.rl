# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun count(type T) -> Int:
  let i = 0
  # CHECK: 6:5: error: cannot assign a StringLiteral to a variable holding an Int
  i = "one"
  return i

fun main() -> Int:
  return 0
