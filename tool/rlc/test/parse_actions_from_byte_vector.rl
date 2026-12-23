# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext

# The last action of a trace is read even when it has no arguments, and so is
# only the number of the action.

import action
import serialization.to_byte_vector

@classes
act play() -> Game:
  frm counter = 0
  while true:
    actions:
      act quit()
      return

      act count(Int x)
      counter = counter + x

fun main() -> Int:
  let bytes : Vector<Byte>
  let action : AnyGameAction
  if parse_actions(action, bytes).size() != 0:
    return 1

  let quit : GameQuit
  action = quit
  append_to_byte_vector(action, bytes)
  if bytes.size() != 8 or parse_actions(action, bytes).size() != 1:
    return 2

  let count : GameCount
  count.x = 4
  bytes.clear()
  action = count
  append_to_byte_vector(action, bytes)
  action = quit
  append_to_byte_vector(action, bytes)

  let trace = parse_actions(action, bytes)
  if trace.size() != 2:
    return 3
  let game = play()
  if !apply(trace, game) or !game.is_done() or game.counter != 4:
    return 4

  # an action that is cut short is left out
  bytes.pop()
  if parse_actions(action, bytes).size() != 1:
    return 5
  return 0
