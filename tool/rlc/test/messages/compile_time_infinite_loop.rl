# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun spin(type T) -> Int:
  let i = 0
  # CHECK: 6:3: error: loop did not terminate after 1000000 iterations during compile time evaluation
  while i < 10:
    i = i * 2
  return i

fun main() -> Int:
  # CHECK: 12:15: remark: while evaluating spin(Int)
  let x = spin(Int)
  return x
