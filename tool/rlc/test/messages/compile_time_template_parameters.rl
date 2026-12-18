# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# CHECK: 4:1: error: compile time functions cannot have template parameters, their type parameters already are compile time values
fun<U> storage(type T) -> type:
  return T

fun main() -> Int:
  return 0
