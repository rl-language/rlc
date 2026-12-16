# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# RUN: rlc %s -O2 -o %t -i %stdlib
# RUN: %t%exeext

import collections.vector

cls Holder:
  Vector<Vector<Int>> tables
  Vector<Int> none

  # The local needs a destructor, so the return is followed by cleanups.
  fun get(Int index) -> ref Vector<Int>:
    let local : Vector<Int>
    local.append(1)
    if index == -1:
      return self.none
    return self.tables.get(index)

fun main() -> Int:
  let holder : Holder
  holder.tables.resize(2)
  holder.tables.get(1).append(42)

  # Writes through the returned reference must reach the member.
  ref table = holder.get(1)
  table.append(7)
  if holder.tables.get(1).size() != 2:
    return 1
  if table.get(0) != 42 or table.get(1) != 7:
    return 2

  ref none = holder.get(-1)
  none.append(3)
  if holder.none.size() != 1:
    return 3
  return 0
