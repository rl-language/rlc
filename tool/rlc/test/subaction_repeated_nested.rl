# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# RUN: rlc %s -O2 -o %t -i %stdlib
# RUN: %t%exeext
# UNSUPPORTED: interpret

act leaf() -> Leaf:
  frm choice = 0
  actions:
    act left()
    choice = 1

    act right()
    choice = 2
  act finish()

act middle() -> Middle:
  act begin()
  subaction* child = leaf()

act outer() -> Outer:
  subaction* first = middle()
  subaction* second = middle()
  act stop()

fun main() -> Int:
  let s = outer()
  if !can s.begin() or can s.finish() or can s.stop():
    return 1
  s.begin()
  if !can s.left() or !can s.right() or can s.begin():
    return 2
  s.left()
  if !can s.finish() or can s.left() or can s.right():
    return 3
  s.finish()
  if !s.first.is_done() or !can s.begin() or can s.stop():
    return 4
  s.begin()
  if !can s.left() or !can s.right() or can s.finish():
    return 5
  s.right()
  if s.second.child.choice != 2 or s.first.child.choice != 1:
    return 6
  if !can s.finish() or can s.stop():
    return 7
  s.finish()
  if !s.second.is_done() or !can s.stop() or can s.begin():
    return 8
  s.stop()
  if !s.is_done() or can s.stop():
    return 9
  return 0
