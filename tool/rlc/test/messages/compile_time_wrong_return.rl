# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun bad(type T) -> Bool:
  # CHECK: 5:3: error: compile time function bad must return a Bool
  return 3

fun main() -> Int:
  return 0
