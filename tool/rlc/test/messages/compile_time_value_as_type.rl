# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun is_number(type T) -> Bool:
  return T is Int

fun main() -> Int:
  # CHECK: 8:11: error: compile time function is_number returns a value, it cannot be used where a type is expected
  let x : is_number(Int)
  return 0
