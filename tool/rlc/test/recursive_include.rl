# RUN: rlc %s -o %t -i %stdlib 
# RUN: %t%exeext

# the same file, with another path
# RUN: rlc %/s -o %t -i %stdlib
# RUN: %t%exeext
# RUN: rlc %S/./recursive_include.rl %s -o %t -i %stdlib
# RUN: %t%exeext
import recursive_include

fun main() -> Int:
  return 0

