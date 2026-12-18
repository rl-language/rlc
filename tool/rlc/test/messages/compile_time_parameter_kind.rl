# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

import collections.vector

# CHECK: 6:1: error: the parameters of compile time functions must be types, Int, Bool, Float or StringLiteral
fun bad(type T, Vector<Int> values) -> Bool:
  return true

fun main() -> Int:
  return 0
