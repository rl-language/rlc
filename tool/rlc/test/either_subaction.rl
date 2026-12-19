# RUN: rlc %s -o %t -i %stdlib 
# RUN: %t%exeext
# UNSUPPORTED: interpret

act inner() -> Inner:
  act asd()

act inner2() -> Inner2:
  act asd2()

act outer() -> Outer:
  frm first = inner()
  frm second = inner2()
  subaction* first, second

fun main() -> Int:
  let state = outer()
  if !can state.asd() or !can state.asd2():
    return 1
  state.asd()
  if state.is_done() or can state.asd() or !can state.asd2():
    return 2
  state.asd2()
  if !state.is_done():
    return 3
  return 0
