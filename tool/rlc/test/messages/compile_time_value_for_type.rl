# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun count(type T, Int base) -> Int:
  return base

fun main() -> Int:
  # CHECK: 8:21: error: argument 1 of compile time function count must be a type, write it as type X
  static_print(count(3, 3))
  return 0
