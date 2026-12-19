# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# UNSUPPORTED: interpret

act inner() -> Inner:
  act a()
  act b()

act outer() -> Outer:
  frm child = inner()
  act start()
  child.a()
  child.b()
  act next()
  subaction child

fun main() -> Int:
  let s = outer()
  s.start()
  s.next()
  # Waiting on a completed child must not re-enable earlier actions.
  if can s.start() or can s.next():
    return 1
  if can s.a() or can s.b():
    return 2
  return 0
