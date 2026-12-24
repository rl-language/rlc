import serialization.print

fun main() -> Int:
  let parsed : Int
  if !from_string(parsed, "41"s):
    return 1
  print("compiled without visual studio "s + to_string(parsed + 1))
  return 0
