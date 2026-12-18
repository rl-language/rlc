# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# CHECK: 4:1: error: compile time function must return a type on every path
fun storage(type T) -> type:
  if T is Int:
    return Float

fun main() -> Int:
  return 0
