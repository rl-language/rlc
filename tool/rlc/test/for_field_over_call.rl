# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s

import collections.vector
import serialization.print

cls A:
  Int x

cls B:
  Bool y

using AB = A | B

fun make() -> A:
  let a : A
  a.x = 3
  return a

# CHECK: A
# CHECK-NEXT: B
# CHECK-NEXT: x
# CHECK-NEXT: 3
fun main() -> Int:
  let values : Vector<AB>
  let value : AB
  values.append(value)
  # The iterated expression is a call with a constant argument.
  for name, field of values.get(0):
    print(name)
  for name, field of make():
    print(name)
    print(field)
  return 0
