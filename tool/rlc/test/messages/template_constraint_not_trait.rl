# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Thing:
  Int x

# CHECK: 7:1: error: Thing is not a trait, it cannot constrain template parameter T
fun<Thing T> f(T x) -> Int:
  return 0

fun main() -> Int:
  return f(1)
