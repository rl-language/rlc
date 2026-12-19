# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun main() -> Int:
  # CHECK: 5:3: error: variables holding types can only be used in compile time functions
  let t : type
  return 0
