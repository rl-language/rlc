# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun storage(type T) -> type:
  return T

# CHECK: 7:1: error: Multiple definitions of compile time function storage
fun storage(type T) -> type:
  return T

fun main() -> Int:
  return 0
