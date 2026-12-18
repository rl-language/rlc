# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun storage(type T) -> type:
  return T

# CHECK: 7:1: error: compile time function storage cannot be called here yet
cls A:
  storage(Int) x

fun main() -> Int:
  let a : A
  return a.x
