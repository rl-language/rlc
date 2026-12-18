# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun store(type T) -> type:
  return T

fun main() -> Int:
  # CHECK: 8:16: error: compile time function store returns a type, it can only be called where a type is expected
  let x = store(Int)
  return 0
