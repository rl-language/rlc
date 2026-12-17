# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# CHECK: 5:1: error: No known type named Missing
const A = make()
fun make() -> Missing:
  let x : Missing
  return x

fun main() -> Int:
  return 0
