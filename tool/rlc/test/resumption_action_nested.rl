# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s
# RUN: rlc %s -O2 -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s
# UNSUPPORTED: interpret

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

fun<T> group_name(T groups, Int index) -> String:
  let i = 0
  let result = "none"s
  for group of groups:
    if i == index:
      for name, action of group:
        result.append(" ")
        result.append(name)
    i = i + 1
  return result

# Both middle frames offer the same choices, so they share the groups.
# The bound Int must be absent. Each pick contributes two Bool values.
# CHECK: 3
# CHECK-NEXT: MatchPick
# CHECK-NEXT: MatchSkip
# CHECK-NEXT: 1
# CHECK-NEXT: MatchFinish
# CHECK-NEXT: 1
# CHECK-NEXT: MatchStop
# CHECK-NEXT: none MatchPick MatchSkip
# CHECK-NEXT: none MatchFinish
# CHECK-NEXT: none MatchPick MatchSkip
# CHECK-NEXT: none MatchFinish
# CHECK-NEXT: none MatchStop
# CHECK-NEXT: none
fun main() -> Int:
  let groups : ResumptionMatchAction
  if enumerate(groups).size() != 5:
    return 1
  for group of groups:
    show_group(group)
  let flat : AnyMatchAction
  if enumerate(flat).size() != 5:
    return 3

  let state = play()
  print(group_name(groups, resumption_group(groups, state.resume_index)))
  state.pick(true)
  print(group_name(groups, resumption_group(groups, state.resume_index)))
  state.finish()
  print(group_name(groups, resumption_group(groups, state.resume_index)))
  state.skip()
  print(group_name(groups, resumption_group(groups, state.resume_index)))
  state.finish()
  print(group_name(groups, resumption_group(groups, state.resume_index)))
  state.stop()
  print(group_name(groups, resumption_group(groups, state.resume_index)))
  return 0
