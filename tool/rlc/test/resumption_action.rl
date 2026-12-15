# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s

import action

@classes
act play() -> Game:
  actions:
    act a1()
    act a2()
  act a3()
  actions:
    act a4()
    act a5()

# CHECK: group
# CHECK-NEXT: GameA1
# CHECK-NEXT: GameA2
# CHECK-NEXT: group
# CHECK-NEXT: GameA3
# CHECK-NEXT: group
# CHECK-NEXT: GameA4
# CHECK-NEXT: GameA5
fun main() -> Int:
  let groups : ResumptionGameAction
  for group of groups:
    print("group")
    for name, action of group:
      print(name)
  let flat : AnyGameAction
  if enumerate(groups).size() != 5 or enumerate(flat).size() != 5:
    return 1
  return 0
