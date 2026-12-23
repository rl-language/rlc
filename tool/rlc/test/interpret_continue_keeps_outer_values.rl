# RUN: rlc %s --interpret -i %stdlib
# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext

import range
import collections.vector

# continue and break leave a loop, and destroy only the values declared in it
fun main() -> Int:
    let outside : Vector<Int>
    outside.append(4)
    let seen = 0
    for i in range(3):
        let inside : Vector<Int>
        inside.append(i)
        if inside[0] == 1:
            continue
        seen = seen + outside[0]
    for i in range(3):
        for j in range(2):
            if j == 0:
                continue
            seen = seen + outside[0]
            break
        if i == 1:
            break
    if seen == 16 and outside.size() == 1:
        return 0
    return 1
