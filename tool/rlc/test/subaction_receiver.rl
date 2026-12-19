# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# RUN: rlc %s -O2 -o %t -i %stdlib
# RUN: %t%exeext
# UNSUPPORTED: interpret

act child() -> Child:
  act first()
  act second()

fun choose(Int calls) -> Int:
  calls = calls + 1
  return 1

act parent(Bool loop) -> Parent:
  frm tasks : Child[2]
  tasks[0] = child()
  tasks[1] = child()
  frm calls = 0
  if loop:
    subaction* tasks[choose(calls)]
  else:
    subaction tasks[choose(calls)]
    subaction tasks[choose(calls)]
  act finish()

fun check(Bool loop) -> Int:
  let s = parent(loop)
  # Suspending on the selected frame must not evaluate choose twice.
  if s.calls != 1:
    return 1
  s.first()
  if !can s.second() or can s.first():
    return 2
  s.second()
  if !s.tasks[1].is_done() or s.tasks[0].is_done():
    return 3
  s.finish()
  if !s.is_done():
    return 4
  return 0

fun main() -> Int:
  let result = check(true)
  if result != 0:
    return result
  return check(false)
