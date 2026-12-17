# RUN: rlc %s --format -i %stdlib > %t.rl
# RUN: FileCheck %s --input-file %t.rl
# RUN: rlc %t.rl --format -i %stdlib | diff %t.rl -
# RUN: rlc %t.rl -o %t -i %stdlib
# RUN: %t%exeext

import action

# CHECK: {{^}}const LIMIT = 3{{$}}
const LIMIT = 3
# CHECK: {{^}}const SCALE = 2.5{{$}}
const SCALE = 2.5
# CHECK: {{^}}const TABLE = make_table(){{$}}
const TABLE = make_table()

fun make_table() -> Int:
  return LIMIT * 2

@classes
act play() -> Game:
  act pick(Bool flag)

fun make_actions() -> Vector<AnyGameAction>:
  let x : AnyGameAction
  return enumerate(x)

# CHECK: {{^}}const ACTIONS = make_actions(){{$}}
const ACTIONS = make_actions()

fun main() -> Int:
  if SCALE < 2.0:
    return 1
  return TABLE + ACTIONS.size() - 8
