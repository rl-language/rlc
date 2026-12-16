# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# CHECK: 4:1: error: Function nothing used to initialize A does not return a value
const A = nothing()

fun nothing():
  return

fun main() -> Int:
  return 0
