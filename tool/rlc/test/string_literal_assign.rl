# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s

# Assigning string literals, alone or inside a class, copies them.

import serialization.print

cls Holder:
  StringLiteral name

# CHECK: second
# CHECK-NEXT: y
# CHECK-NEXT: x
fun main() -> Int:
  let a = "first"
  a = "second"
  print(a)
  let h : Holder
  h.name = "x"
  let k = h
  k.name = "y"
  print(k.name)
  print(h.name)
  return 0
