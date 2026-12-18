# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun one() -> Int:
  return 1

fun storage(type T) -> type:
  # CHECK: 8:14: error: one is not a compile time function, compile time functions can only call compile time functions
  let x = one()
  return T

fun main() -> Int:
  return 0
