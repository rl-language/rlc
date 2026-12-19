# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s
# RUN: rlc %s -o %t -i %stdlib -O2 --sanitize
# RUN: %t%exeext | FileCheck %s
# RUN: rlc %s -o %t -i %stdlib -O2 -g
# RUN: %t%exeext | FileCheck %s
# RUN: rlc %s --ir -g -o - -i %stdlib | FileCheck %s --check-prefix=DEBUG
# UNSUPPORTED: interpret

import collections.vector
import serialization.print

# SUM is declared before TABLE but its initializer reads TABLE, so TABLE
# must be initialized first.
# The code that initializes each global points to its declaration.
# DEBUG-DAG: !DILocation(line: [[@LINE+1]], column: 1, scope:
const SUM = table_sum()
# DEBUG-DAG: !DILocation(line: [[@LINE+1]], column: 1, scope:
const TABLE = make_table()
# DEBUG-DAG: !DILocation(line: [[@LINE+1]], column: 1, scope:
const START = play()
const LIMIT = 3

act play() -> Game:
  frm counter = 0
  while counter != LIMIT:
    act step()
    counter = counter + 1

fun make_table() -> Vector<Int>:
  print("make_table")
  let table : Vector<Int>
  let i = 0
  while i != 10:
    table.append(i * i)
    i = i + 1
  return table

fun table_sum() -> Int:
  print("table_sum")
  let total = 0
  for value in TABLE:
    total = total + value
  return total

# Initializers run once, before main, in dependency order.
# CHECK: make_table
# CHECK-NEXT: table_sum
# CHECK-NEXT: main
# CHECK-NEXT: 10 9 285
# CHECK-NEXT: done 0
fun main() -> Int:
  print("main")
  print(to_string(TABLE.size()) + " "s + to_string(TABLE.get(3)) + " "s + to_string(SUM))
  # copies of a global start from the stored state
  let game = START
  game.step()
  game.step()
  game.step()
  if !game.is_done():
    return 1
  print("done "s + to_string(START.counter))
  return 0
