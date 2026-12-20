# RUN: rlc %s -o %t -i %stdlib && %t%exeext | FileCheck %s
# RUN: rlc --interpret %s -i %stdlib | FileCheck %s

# lists of values that are not primitive types are copied element by element
import string
import serialization.print
import collections.vector

fun total(String[3] xs) -> Int:
    return xs[0].size() + xs[1].size() + xs[2].size()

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
    return 0
