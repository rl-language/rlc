# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Point:
  Int x

fun main() -> Int:
  # CHECK: 8:28: error: alternative_count requires an alternative, but Point is not an alternative
  let n = alternative_count(Point)
  return n
