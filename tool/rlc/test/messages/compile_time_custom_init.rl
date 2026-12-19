# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Counter:
  Int n
  fun init():
    self.n = 5

fun count(type T) -> Int:
  # CHECK: 10:17: error: Counter cannot be used in compile time functions, because the program declares an init function for it or for one of its fields
  let counter : Counter
  return counter.n

fun main() -> Int:
  return 0
