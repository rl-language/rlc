# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun ratio(type T, Int divisor) -> Int:
  # CHECK: 5:13: error: division by zero during compile time evaluation
  return 10 / divisor

fun main() -> Int:
  # CHECK: 9:16: remark: while evaluating ratio(Int, 0)
  let y = ratio(Int, 0)
  return y
