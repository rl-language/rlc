# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun f(Int x) -> Int:
  return x

fun main() -> Int:
  # CHECK: 8:12: error: types can only be passed as arguments to compile time functions
  return f(type Int)
