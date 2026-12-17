# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# A name that is still unknown after actions are type checked is reported.
# CHECK: 5:1: error: No known type named AnyGamAction
fun count(Vector<AnyGamAction> list) -> Int:
  return list.size()

act play() -> Game:
  act pick(Bool flag)

fun main() -> Int:
  return 0
