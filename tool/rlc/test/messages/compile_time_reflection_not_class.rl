# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun main() -> Int:
  # CHECK: 5:22: error: field_count requires a class, but Int is not a class
  let n = field_count(Int)
  return n
