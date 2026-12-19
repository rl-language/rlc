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

@classes
act play() -> Game:
  subaction* first = leaf()
  subaction* second = leaf()
  act stop()

fun<T> names(Vector<T> list) -> String:
  let result = "candidates"s
  let i = 0
  while i < list.size():
    result.append(" ")
    result.append(to_string(list.get(i)))
    i = i + 1
  return result

fun<G, A> filled(ActionGroupCache<G, A> cache) -> Int:
  let count = 0
  let i = 0
  while i < cache._filled.size():
    if cache._filled.get(i):
      count = count + 1
    i = i + 1
  return count

# Each group is enumerated the first time the game waits on it.
# CHECK: 0
# CHECK-NEXT: candidates pick {flag: true} pick {flag: false} skip {}
# CHECK-NEXT: 1
# CHECK-NEXT: candidates finish {}
# CHECK-NEXT: 2
# The second leaf reuses both cached groups.
# CHECK-NEXT: candidates pick {flag: true} pick {flag: false} skip {}
# CHECK-NEXT: candidates finish {}
# CHECK-NEXT: 2
# CHECK-NEXT: candidates stop {}
# CHECK-NEXT: 3
# A finished game has no candidates.
# CHECK-NEXT: candidates
# CHECK-NEXT: 5
fun main() -> Int:
  let cache : ActionGroupCache<ResumptionGameAction, AnyGameAction>
  print(filled(cache))
  let state = play()
  print(names(cache.get(state.resume_index)))
  print(filled(cache))
  state.skip()
  print(names(cache.get(state.resume_index)))
  print(filled(cache))
  state.finish()
  print(names(cache.get(state.resume_index)))
  state.pick(true)
  print(names(cache.get(state.resume_index)))
  print(filled(cache))
  state.finish()
  print(names(cache.get(state.resume_index)))
  print(filled(cache))
  state.stop()
  print(names(cache.get(state.resume_index)))

  # Applies the first legal candidate until a new game ends.
  let game = play()
  let moves = 0
  while !game.is_done():
    ref candidates = cache.get(game.resume_index)
    let i = 0
    let applied = false
    while i < candidates.size() and !applied:
      if can apply(candidates.get(i), game):
        apply(candidates.get(i), game)
        applied = true
      i = i + 1
    if !applied:
      return 1
    moves = moves + 1
  print(moves)
  return 0
