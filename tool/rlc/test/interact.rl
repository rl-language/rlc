# RUN: split-file %s %t.dir
# RUN: rlc --interact=play --safe %t.dir/game.rl -i %stdlib < %t.dir/input | FileCheck %s
# RUN: rlc --interact=play %t.dir/game.rl -i %stdlib < %t.dir/quit | FileCheck %s --check-prefix=QUIT
# RUN: not rlc --interact=turn %t.dir/game.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=MISSING
# RUN: not rlc --interact=stuck %t.dir/game.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=STUCK
# RUN: not rlc --interact=play --interpret %t.dir/game.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=FLAGS
# RUN: rlc --interact=buttons %t.dir/game.rl -i %stdlib < %t.dir/press | FileCheck %s --check-prefix=BUTTONS
# RUN: rlc --interact=buttons %t.dir/game.rl -i %stdlib < %t.dir/empty | FileCheck %s --check-prefix=EOF
# UNSUPPORTED: interpret

# CHECK: start
# CHECK-NEXT: 0. click <id: Int>
# CHECK-NEXT: > Invalid or unavailable action
# CHECK-NEXT: > Invalid or unavailable action
# CHECK-NEXT: > Invalid or unavailable action
# CHECK-NEXT: > clicked 4
# CHECK-NEXT: 0. move 1 false
# CHECK-NEXT: 1. move 2 false
# CHECK-NEXT: 2. move 2 true
# CHECK-NEXT: > moved 2
# CHECK-NEXT: 0. pick left
# CHECK-NEXT: 1. pick right
# CHECK-NEXT: > 0. finish
# CHECK-NEXT: > finished
# QUIT: 0. click
# QUIT-NOT: clicked
# MISSING: no action turn without arguments
# STUCK: No legal actions
# FLAGS: cannot be combined

# BUTTONS: 0. press
# BUTTONS-NEXT: > pressed
# BUTTONS-NEXT: 0. release
# BUTTONS-NEXT: > released
# EOF: 0. press
# EOF-NOT: pressed

#--- empty
#--- press
0
release
#--- input
click bad
finish
click -1
click 4
2
pick right
finish
#--- quit
:quit
#--- game.rl
import bounded_arg
import enum_utils
import serialization.print

enum Side:
  left
  right

act turn(frm Int limit) -> Turn:
  act move(BInt<0, 3> n, Bool boost) { n.value > 0, !boost or n.value == limit }
  print("moved "s + to_string(n.value))

act play() -> Game:
  print("start")
  act click(Int id) { id >= 0 }
  print("clicked "s + to_string(id))
  subaction* current = turn(2)
  act pick(Side side)
  if as_int(side) == 1:
    act finish()
    print("finished")

act stuck() -> Stuck:
  act wait() { false }

act buttons() -> Buttons:
  frm down = false
  while true:
    actions:
      act press() { !down }
        down = true
        print("pressed")
      act release() { down }
        print("released")
        return
