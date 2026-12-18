# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun count(type T, Int base) -> Int:
  return base

fun main() -> Int:
  let x = 3
  # CHECK: 9:16: error: this value is not known at compile time
  let y = count(Int, x)
  return y
