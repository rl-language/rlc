# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun inner(type T) -> type:
  return element_type(T)

fun main() -> Int:
  # CHECK: 4:3: error: element_type requires an array, but Bool is not an array
  # CHECK: 9:11: remark: while evaluating inner(Bool)
  let x : inner(Bool)
  return 0
