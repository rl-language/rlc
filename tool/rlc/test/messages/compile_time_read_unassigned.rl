# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun pick(type T) -> type:
  let result : type
  # CHECK: 6:3: error: this value is read before it is assigned
  let copy = result
  copy = result
  return copy

fun main() -> Int:
  let x : pick(Int)
  return 0
