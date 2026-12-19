# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Visit:
  type last

fun main() -> Int:
  # CHECK: 8:3: error: values of type Visit can only be used in compile time functions
  let visit : Visit
  return 0
