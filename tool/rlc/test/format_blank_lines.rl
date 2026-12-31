# RUN: rlc %s -i %stdlib --format | diff %s -

# Requirements that do not fit in one line go on one line each.
# Blank lines stay where they are written, and none are added, also after a
# statement that spans many lines.
import range

enum Deal:
  one:
    Int gives = 1
  two:
    Int gives = 2

fun count(Int n) -> Int:
  let sum = 0
  for i in range(n):
    if i == 1:
      sum = sum + 1
    else if i == 2:
      sum = sum + 2
    else:
      while sum < 3:
        sum = sum + 1
  sum = sum + 1

  while sum < 10:
    for i in range(n):
      sum = sum + i
    sum = sum + 1

  sum = sum + 1
  for i in range(n):
    sum = sum + i

  return sum

fun next(Int n) -> Int:
  return n + 1

fun fits(Int first, Int second) -> Int { first != 0, second != 0, first + second < 100000000 }:
  return first

fun long(Int first, Int second) -> Int {
    first != 0,
    second != 0 or first == 1,
    first + second < 100000000,
    first - second > 0
}:
  return first

@classes
act play() -> Game:
  actions:
    act take(Int amount) {
        amount != 0,
        amount != 1000000000000,
        amount != 2000000000000,
        amount != 3000000000000
    }
    act skip()
    if true:
      return

    act stop()
