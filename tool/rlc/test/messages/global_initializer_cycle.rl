# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# CHECK: 4:1: error: The initialization of global A depends on its own value
const A = read_b()
const B = read_a()

fun read_a() -> Int:
  return A

fun read_b() -> Int:
  return B + 1

fun main() -> Int:
  return A
