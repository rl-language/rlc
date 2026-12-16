# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# CHECK: 4:1: error: No function named make without arguments to initialize A
const A = make()

fun make(Int x) -> Int:
  return x

fun main() -> Int:
  return A
