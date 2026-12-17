# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# CHECK: 4:1: error: No known trait named Missing
fun<Missing T> f(T x) -> Int:
  return 0

fun main() -> Int:
  return f(1)
