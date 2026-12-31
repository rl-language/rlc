# RUN: rlc %s --format -i %stdlib > %t.rl
# RUN: diff %s %t.rl
# RUN: not rlc %s -i %stdlib --interpret 2>&1 | FileCheck %s --check-prefix=MESSAGE

# A comment stays where it was written, also at the end of a line. The one after
# an assert is not a part of its message.
# MESSAGE: {{^|[^a-z]}}the message{{$|[^a-z]}}

import collections.vector

# before the enum
enum Kind: # after enum
  # before one
  one # after one
  # before two
  two

  # after a blank
  three: # after three
    # before a
    Int a = 1 # after a
  # before fun
  fun f() -> Int: # after fun
    return 1 # after return

cls Thing: # after cls
  # before x
  Int x # after x
  # before y
  Vector<Int> y # after y

  # before f
  fun g(): # after g
    let a : Int # after a
    let b = 1 # after b
    let c : Vector<Int> # after c
    ref d = b # after d
    b = 2 # after assign
    if b == 1: # after if
      # in if
      b = 3 # after if body
    else if b == 3: # after else if
      b = 5 # five
    else: # after else
      b = 4 # after else body
    for i in self.y: # after for
      continue # after continue
    while true: # after while
      break # after break
    self.y.append(1) # after call
    assert(self.x == 0, "the message") # after assert
    self.x = b # after member
    return # after return

const K = 3 # after const
using V = Vector<Int> # after using

fun main() -> Int: # after main
  let t : Thing # after t
  let v : V # after v
  let arr : Int[3] # after arr
  let alt : Int | Bool # after alt
  # in main
  alt = true # after alt set
  if alt is Bool: # after is
    alt = 2
  t.x = 1
  t.g()
  return 0 # end

# before map
map size: # after map
  # before row
  Int -> Bool
