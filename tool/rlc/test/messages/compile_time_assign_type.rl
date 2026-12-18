# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun pick(type T) -> type:
  let F = T
  # CHECK: 6:5: error: cannot assign an Int to a variable holding a type
  F = 3
  return F

fun main() -> Int:
  return 0
