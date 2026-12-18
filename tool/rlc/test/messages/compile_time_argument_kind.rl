# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun count(type T, Int base) -> Int:
  return base

fun main() -> Int:
  # CHECK: 8:21: error: argument 2 of compile time function count must be an Int
  static_print(count(Int, true))
  return 0
