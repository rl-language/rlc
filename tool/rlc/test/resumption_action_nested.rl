# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s
# RUN: rlc %s -O2 -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s

import action

act leaf(Int owner) -> Leaf:
  actions:
    act pick(Int owner, Bool flag)
    act skip(Int owner)
  act finish(Int owner)

act middle() -> Middle:
  frm player = 1
  subaction*(player) child = leaf(player)

@classes
act play() -> Match:
  subaction* first = middle()
  subaction* second = middle()
  act stop()

fun<T> show_group(T group):
  print(enumerate(group).size())
  for name, action of group:
    print(name)

# The bound Int must be absent. Each pick contributes two Bool values.
# CHECK: 3
# CHECK-NEXT: MatchPick
# CHECK-NEXT: MatchSkip
# CHECK-NEXT: 1
# CHECK-NEXT: MatchFinish
# CHECK-NEXT: 3
# CHECK-NEXT: MatchPick
# CHECK-NEXT: MatchSkip
# CHECK-NEXT: 1
# CHECK-NEXT: MatchFinish
# CHECK-NEXT: 1
# CHECK-NEXT: MatchStop
fun main() -> Int:
  let groups : ResumptionMatchAction
  let values = enumerate(groups)
  if values.size() != 9:
    return 1
  let i = 0
  for group of groups:
    show_group(group)
    using Group = type(group)
    if i != 0 and values.get(0) is Group:
      return 4
    if !(values.get(i) is Group):
      return 2
    i = i + enumerate(group).size()
  let flat : AnyMatchAction
  if enumerate(flat).size() != 5:
    return 3
  return 0
