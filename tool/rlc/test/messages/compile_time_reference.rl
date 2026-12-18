# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun count(type T) -> Int:
  let a = 1
  # CHECK: 6:3: error: compile time functions cannot declare references, use let
  ref b = a
  return b

fun main() -> Int:
  return 0
