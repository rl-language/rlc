# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun main() -> Int:
  # CHECK: 5:21: error: array_size requires an array, but Int is not an array
  let n = array_size(Int)
  return n
