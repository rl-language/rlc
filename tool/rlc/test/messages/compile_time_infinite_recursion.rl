# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun forever(type T) -> type:
  # CHECK: 5:3: error: evaluation of forever(Int) exceeded the maximum depth of 128 nested compile time calls
  return forever(T)

fun main() -> Int:
  # CHECK: 9:11: remark: while evaluating forever(Int)
  let x : forever(Int)
  return 0
