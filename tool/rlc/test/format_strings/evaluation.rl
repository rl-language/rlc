# RUN: rlc %s -o %t -i %stdlib --sanitize && %t%exeext | FileCheck %s
# RUN: rlc --interpret %s -i %stdlib | FileCheck %s
# RUN: rlc %s --format -i %stdlib > %t.rl
# RUN: rlc %t.rl --format -i %stdlib | diff %t.rl -

# a format string is built where it is written, each time it is evaluated
import string
import serialization.print

fun differs(String text, StringLiteral expected) -> Bool:
    return text.not_equal(expected)

fun mark(StringLiteral name) -> Int:
    print(name)
    return 0

fun first(Int a, String b) -> String:
    return b

gen counted(Int i):
    """
    @i@
    """

fun main() -> Int:
    # the condition of a while loop builds its string on every iteration
    let i = 0
    while differs("""
                  @i@
                  """, "3"):
        i = i + 1
    # CHECK: 3
    print(i)

    # also when a generator call holds it
    let j = 0
    while differs(counted(j), "2"):
        j = j + 1
    # CHECK-NEXT: 2
    print(j)

    # the right side of and and or is built only when it runs
    # CHECK-NEXT: skipped
    if false and differs("""
                         @mark("and")@
                         """, ""):
        print("wrong")
    else:
        print("skipped")
    # CHECK-NEXT: taken
    if true or differs("""
                       @mark("or")@
                       """, ""):
        print("taken")
    # CHECK-NEXT: and
    # CHECK-NEXT: built
    if true and differs("""
                        @mark("and")@
                        """, "1"):
        print("built")

    # arguments are evaluated in order, the format string included
    # CHECK-NEXT: left
    # CHECK-NEXT: right
    # CHECK-NEXT: 0
    print(first(mark("left"), """
                              @mark("right")@
                              """))
    return 0
