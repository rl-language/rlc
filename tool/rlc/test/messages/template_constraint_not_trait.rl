# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

cls Thing:
  Int x

# CHECK: 7:1: error: T is a value of type Thing, it cannot be used as a type
fun<Thing T> f(T x) -> Int:
  return 0

fun main() -> Int:
  return f(1)
