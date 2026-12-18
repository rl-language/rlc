# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Point:
  Int x

fun second(type T) -> type:
  # CHECK: 8:25: error: index 1 is out of range of a list of 1 elements during compile time evaluation
  let F = field_types(T)[1]
  return F

fun main() -> Int:
  # CHECK: 13:11: remark: while evaluating second(Point)
  let p : second(Point)
  return 0
