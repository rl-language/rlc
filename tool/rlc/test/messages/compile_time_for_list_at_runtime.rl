# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Point:
  Int x

fun main() -> Int:
  # CHECK: 8:26: error: field_names returns a list, which can only be used in compile time functions and static_print
  for name in field_names(Point):
    return 1
  return 0
