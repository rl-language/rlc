# RUN: rlc %s -o %t -i %stdlib --sanitize && %t%exeext | FileCheck %s
# RUN: rlc --interpret %s -i %stdlib | FileCheck %s

# lists of values that are not primitive types are copied element by element
import string
import serialization.print
import collections.vector

fun total(String[3] xs) -> Int:
    return xs[0].size() + xs[1].size() + xs[2].size()

fun mark(StringLiteral name) -> String:
    print(name)
    return "x"s

fun first(String[1] xs) -> String:
    return xs[0]

fun pair(Int i) -> String[2]:
    return [to_string(i), "!"s]

fun main() -> Int:
    let names = [" "s, "X"s, "O"s]
    # CHECK: X
    print(names[1])

    # CHECK-NEXT: 6
    print(to_string(total(["ab"s, "c"s, "def"s])))

    let i = 0
    while i < 2:
        let inner = ["q"s, to_string(i)]
        # CHECK-NEXT: q0
        # CHECK-NEXT: q1
        print(inner[0].add(inner[1]))
        i = i + 1

    # to_vector turns a list into a vector
    let symbols = to_vector([" "s, "X"s, "O"s])
    symbols.append("?"s)
    # CHECK-NEXT: [" ", "X", "O", "?"]
    print(to_string(symbols))

    # a list in the condition of a while loop is built on every iteration
    let j = 0
    while total([to_string(j), "a"s, "b"s]) < 4:
        j = j + 10
    # CHECK-NEXT: 10
    print(j)

    # the right side of and and or is built only when it runs
    # CHECK-NEXT: skipped
    if false and first([mark("and")]).size() == 1:
        print("wrong")
    else:
        print("skipped")
    # CHECK-NEXT: taken
    if true or first([mark("or")]).size() == 1:
        print("taken")

    # elements are evaluated in order with the arguments around them
    # CHECK-NEXT: left
    # CHECK-NEXT: right
    let joined = mark("left").add(first([mark("right")]))
    # CHECK-NEXT: xx
    print(joined)

    # lists of lists, and lists returned by functions
    let grid = [["a"s, "b"s], pair(3)]
    # CHECK-NEXT: b3!
    print(grid[0][1].add(grid[1][0]).add(grid[1][1]))
    return 0
