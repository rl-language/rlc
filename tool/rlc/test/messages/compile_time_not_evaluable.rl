# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun storage(type T) -> type:
  # CHECK: 5:11: error: this cannot be used in a compile time function
  let x = 1
  return T

fun main() -> Int:
  return 0
