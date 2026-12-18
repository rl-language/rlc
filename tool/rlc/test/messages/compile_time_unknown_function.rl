# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun main() -> Int:
  # CHECK: 5:11: error: No known compile time function named missing
  let x : missing(Int)
  return 0
