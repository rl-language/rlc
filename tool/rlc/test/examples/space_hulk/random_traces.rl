# RUN: python %pyscript/test.py %s --stdlib %stdlib --rlc rlc
# UNSUPPORTED: interpret

import range
import action
import serialization.to_byte_vector
import serialization.print
import main

fun next_random(Int seed) -> Int:
  seed = ((seed * 1103515245) + 12345) % 2147483648
  return seed / 65536

# Plays a random game, writing its actions as bytes, and reads them again after
# each one, so that every kind of action is once the last of a trace. The game
# is saved and loaded too, and goes on from there.
fun keeps_the_trace(Int seed) -> Bool:
  let action : AnyGameAction
  let all = enumerate(action)
  let state = play()
  let legal = make_valid_actions_vector(all, state)
  let bytes : Vector<Byte>
  let count = 0
  while !state.is_done():
    get_valid_actions(legal, all, state)
    let choices : Vector<Int>
    for i in range(all.size()):
      if legal[i] != byte(0):
        choices.append(i)
    ref chosen = all[choices[next_random(seed) % choices.size()]]
    append_to_byte_vector(chosen, bytes)
    apply(chosen, state)
    count = count + 1
    let loaded = play()
    if !from_byte_vector(loaded, as_byte_vector(state)) or !(to_string(loaded) == to_string(state)):
      return false
    state = loaded
    let trace = parse_actions(action, bytes)
    if trace.size() != count or !(to_string(trace[count - 1]) == to_string(chosen)):
      return false

  let replayed = play()
  return apply(parse_actions(action, bytes), replayed) and to_string(replayed) == to_string(state)

fun test_random_games_keep_their_trace() -> Bool:
  for seed in range(3):
    if !keeps_the_trace(seed + 1):
      return false
  return true
