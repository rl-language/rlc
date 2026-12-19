# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Label:
  Int length

fun label(type T) -> Label:
  let result : Label
  return result

fun main() -> Int:
  # CHECK: 12:16: error: label returns an instance of Label, which can only be used in compile time functions and static_print
  let l = label(Int)
  return 0
