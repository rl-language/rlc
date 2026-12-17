# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

import action

# CHECK: 15:15: error: Global ACTIONS cannot be used inside an action because it is initialized by make_actions, whose signature refers to AnyGameAction, which is not known while actions are type checked
# CHECK: 10:1: remark: Declared here
fun make_actions() -> Vector<AnyGameAction>:
  let x : AnyGameAction
  return enumerate(x)
const ACTIONS = make_actions()

@classes
act play() -> Game:
  act pick(Bool flag)
  let count = ACTIONS.size()
