# RUN: rlc %s -o %t%exeext -i %stdlib
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --interpret
# RUN: rlc %s -i %stdlib --format | diff %s -

# The action functions used by a subaction can be written after it.

act timed(frm One phase) -> Timed:
  phase.cards = 3
  subaction* phase

  act stop()

act timed_one -> TimedOne = round<One>

act<T> round(frm T phase) -> Round:
  actions:
    act wait(frm Int x)
      x = 2
    act play()
      subaction phase

act one(frm Int cards) -> One:
  act take(Int i)
  cards = cards + i

fun main() -> Int:
  let a = timed(one(1))
  a.take(2)
  a.stop()
  if a.phase.cards != 5:
    return 1
  let b = timed_one(one(1))
  b.play()
  b.take(4)
  if b.phase.cards != 5 or !b.is_done():
    return 2
  return 0
