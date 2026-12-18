# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun main() -> Int:
  let x = 4
  # CHECK: 6:18: error: static_print can only print types and values known at compile time
  static_print(x + 1)
  return 0
