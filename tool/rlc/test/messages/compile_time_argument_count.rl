# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun storage(type T) -> type:
  return T

fun main() -> Int:
  # CHECK: 8:11: error: compile time function storage expects 1 arguments, but 2 were provided
  let x : storage(Int, Bool)
  return 0
