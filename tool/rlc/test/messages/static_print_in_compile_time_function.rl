# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun storage(type T, Int n) -> type:
  # CHECK: 5:19: error: division by zero during compile time evaluation
  static_print(10 / n)
  return T

fun main() -> Int:
  # CHECK: 10:11: remark: while evaluating storage(Int, 0)
  let x : storage(Int, 0)
  return 0
