# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

import action

# CHECK: 10:15: error: Function make_actions cannot be used inside an action because its signature refers to AnyGameAction, which is not known while actions are type checked
# CHECK: 12:1: remark: Declared here
@classes
act play() -> Game:
  act pick(Bool flag)
  let count = make_actions().size()

fun make_actions() -> Vector<AnyGameAction>:
  let x : AnyGameAction
  return enumerate(x)
