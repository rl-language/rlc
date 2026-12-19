# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s
# RUN: rlc %s -O2 -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s
# UNSUPPORTED: interpret

import action

act leaf() -> Leaf:
  actions:
    act pick(Bool flag)
    act skip()
  act finish()

# Lists the same choices as the first wait of leaf in another order.
act swapped() -> Swapped:
  actions:
    act skip()
    act pick(Bool flag)

act middle() -> Middle:
  subaction* child = leaf()
  act rest()

# leaf is awaited directly, through middle and in a loop.
@classes
act play() -> Game:
  subaction* direct = leaf()
  subaction* nested = middle()
  subaction* other = swapped()
  frm i = 0
  while i < 2:
    subaction* looped = leaf()
    i = i + 1
  act stop()

fun<T> group_name(T groups, Int index) -> String:
  let i = 0
  let result = "group"s
  for group of groups:
    if i == index:
      for name, action of group:
        result.append(" ")
        result.append(name)
    i = i + 1
  if index == -1:
    result.append(" none")
  return result

fun<T> count_groups(T groups) -> Int:
  let count = 0
  for group of groups:
    count = count + 1
  return count

fun show(Game state):
  let groups : ResumptionGameAction
  print(group_name(groups, resumption_group(groups, state.resume_index)))

# Groups are distinct sets of choices numbered by first appearance.
# CHECK: 4
# CHECK-NEXT: group GamePick GameSkip
# CHECK-NEXT: group GameFinish
# CHECK-NEXT: group GameRest
# CHECK-NEXT: group GameStop
# CHECK-NEXT: 6

# The live group follows the game through every reuse of leaf.
# CHECK-NEXT: group GamePick GameSkip
# CHECK-NEXT: group GameFinish
# CHECK-NEXT: group GamePick GameSkip
# CHECK-NEXT: group GameFinish
# CHECK-NEXT: group GameRest
# CHECK-NEXT: group GamePick GameSkip
# CHECK-NEXT: group GamePick GameSkip
# CHECK-NEXT: group GameFinish
# CHECK-NEXT: group GamePick GameSkip
# CHECK-NEXT: group GameFinish
# CHECK-NEXT: group GameStop
# CHECK-NEXT: group none
fun main() -> Int:
  let groups : ResumptionGameAction
  print(count_groups(groups))
  let i = 0
  while i < count_groups(groups):
    print(group_name(groups, i))
    i = i + 1
  print(enumerate(groups).size())

  # Indexes that no live wait uses map to no group.
  if resumption_group(groups, 0) != -1:
    return 1
  if resumption_group(groups, -1) != -1:
    return 2
  if resumption_group(groups, 1000) != -1:
    return 3

  let state = play()
  show(state)
  state.pick(true)
  show(state)
  state.finish()
  show(state)
  state.skip()
  show(state)
  state.finish()
  show(state)
  state.rest()
  show(state)
  state.skip()
  show(state)
  state.pick(false)
  show(state)
  state.finish()
  show(state)
  state.skip()
  show(state)
  state.finish()
  show(state)
  state.stop()
  show(state)
  if !state.is_done():
    return 4
  return 0
