# RUN: split-file %s %t.dir
# RUN: rlc --interpret %t.dir/main.rl -i %stdlib | FileCheck %s
# RUN: rlc %t.dir/main.rl -o %t -i %stdlib && %t%exeext | FileCheck %s
# RUN: not rlc --interpret %t.dir/violation.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=VIOLATION

# The interpreter runs actions as compiled programs do: frames are values
# that can be copied mid-game, each copy resumes on its own, and calling an
# action whose precondition does not hold aborts.

#--- main.rl
import serialization.print

act round(ctx Int score, frm Int limit) -> Round:
  frm moves = 0
  while moves != limit:
    actions:
      act add(Int amount) { amount > 0 }
        score = score + amount
      act double()
        score = score * 2
    moves = moves + 1

act game() -> Game:
  frm score = 0
  frm turn = 0
  act pick(frm Int target) { target > 0 }
  while turn != 2:
    subaction*(score) current = round(score, target)
    turn = turn + 1
  act finish()

# CHECK: before 0 0
# CHECK-NEXT: copy 10 1
# CHECK-NEXT: game 6 0
# CHECK-NEXT: copy 2
# CHECK-NEXT: copy done
# CHECK-NEXT: game 9 1
fun main() -> Int:
  let game = game()
  print("before "s + to_string(game.score) + " "s + to_string(game.turn))
  game.pick(2)
  game.add(5)
  let copy = game
  copy.double()
  print("copy "s + to_string(copy.score) + " "s + to_string(copy.turn))
  game.add(1)
  print("game "s + to_string(game.score) + " "s + to_string(game.current.moves))
  copy.double()
  copy.add(1)
  copy.finish()
  if !copy.is_done() or game.is_done():
    return 1
  print("copy "s + to_string(copy.turn))
  print("copy done")
  game.add(3)
  if can game.add(0):
    return 2
  print("game "s + to_string(game.score) + " "s + to_string(game.current.moves))
  return 0

#--- violation.rl
act guarded() -> Guarded:
  act positive(Int value) { value > 0 }

fun main() -> Int:
  let state = guarded()
  state.positive(0)
  return 0

# VIOLATION: function positive called without respecting precondition.
