# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

fun storage(type T) -> type:
  return T

# CHECK: 7:1: error: calls to compile time functions whose arguments depend on template parameters are only supported inside compile time functions
fun<T> f(storage(T) x) -> T:
  return x

fun main() -> Int:
  return f(3)
