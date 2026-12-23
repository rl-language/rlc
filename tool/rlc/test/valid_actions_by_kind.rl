# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# RUN: rlc %s -o %t2 -i %stdlib -O2
# RUN: %t2%exeext

# get_valid_actions checks the candidates of a kind together. Its answers must
# be those of can apply, for actions of nested frames, for actions that two
# frames share, and wherever the kinds of the candidates change.

import action
import bounded_arg
import collections.vector
import range

cls World:
  Int phase
  Int[4] units

act charge(ctx World world, frm Int who) -> Charge:
  act step_to(BInt<0, 9> x, BInt<0, 11> y) {world.phase == 3, x.value + y.value < world.units[who]}
  act wait()

act move(ctx World world, frm Int who) -> Move:
  act step_to(BInt<0, 9> x, BInt<0, 11> y) {world.phase == 2, x.value * y.value < world.units[who]}
  act stop()

@classes
act play() -> Game:
  frm world : World
  world.units[0] = 3
  world.units[2] = 7
  frm mover : Move
  frm charger : Charge
  frm turns = 0
  while turns < 6:
    turns = turns + 1
    actions:
      act pick(BInt<0, 4> unit) {world.units[unit.value] > 0}
        world.phase = 2
        subaction*(world) mover = move(world, unit.value)
      act attack(BInt<0, 4> foe) {world.units[foe.value] > 0}
        world.phase = 3
        subaction*(world) charger = charge(world, foe.value)

fun agrees(Vector<AnyGameAction> candidates, Game state) -> Bool:
  let mask : Vector<Byte>
  mask.resize(candidates.size())
  # what was there before must not matter
  for i in range(mask.size()):
    mask[i] = byte(i % 2)
  get_valid_actions(mask, candidates, state)
  for i in range(candidates.size()):
    if mask[i] != byte(int(can apply(candidates[i], state))):
      return false
  return true

fun main() -> Int:
  let any : AnyGameAction
  let sorted = enumerate(any)
  # the same with the kinds mixed, some of them many times
  let mixed : Vector<AnyGameAction>
  for i in range(sorted.size()):
    mixed.append(sorted[(i * 37) % sorted.size()])
  # a kind that comes back, and one candidate alone at the end
  let again = sorted
  for i in range(sorted.size()):
    again.append(sorted[i])
  again.append(sorted[0])
  let none : Vector<AnyGameAction>
  let state = play()
  let step = 0
  while !state.is_done():
    if !agrees(sorted, state) or !agrees(mixed, state) or !agrees(again, state) or !agrees(none, state):
      return 1
    let mask = make_valid_actions_vector(sorted, state)
    get_valid_actions(mask, sorted, state)
    let legal : Vector<AnyGameAction>
    for i in range(sorted.size()):
      if mask[i] != byte(0):
        legal.append(sorted[i])
    if legal.empty():
      return 2
    apply(legal[(step * 7 + 3) % legal.size()], state)
    step = step + 1
  if !agrees(sorted, state) or step < 12:
    return 3
  return 0
