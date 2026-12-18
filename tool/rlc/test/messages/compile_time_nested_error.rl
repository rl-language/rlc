# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun inner(type T) -> type:
  return T

fun outer(type T) -> type:
  # CHECK: 8:3: error: compile time function inner expects 1 arguments, but 2 were provided
  return inner(T, T)

fun main() -> Int:
  # CHECK: 12:11: remark: while evaluating outer(Int)
  let x : outer(Int)
  return 0
