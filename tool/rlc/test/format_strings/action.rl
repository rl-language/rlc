# RUN: rlc %s -o %t -i %stdlib --sanitize && %t%exeext | FileCheck %s
# UNSUPPORTED: interpret

# format strings in action functions, also across action statements
import string
import serialization.print

act play() -> Game:
    frm total = 0
    frm log = """
              start
              """
    while total < 3:
        act add(Int value)
        total = total + value
        log.append("""

                   added @value@, total @total@
                   """)

fun main() -> Int:
    let game = play()
    game.add(1)
    game.add(2)
    # CHECK: start
    # CHECK-NEXT: added 1, total 1
    # CHECK-NEXT: added 2, total 3
    print(game.log)
    return 0
