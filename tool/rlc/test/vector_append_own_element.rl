# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext

# appending an element of a vector to that vector, also when it grows
import collections.vector

cls Thing:
    Vector<Int> inner
    Int x

fun main() -> Int:
    let n = 1
    while n < 20:
        let v : Vector<Thing>
        let t : Thing
        t.x = 7
        t.inner.append(5)
        let i = 0
        while i < n:
            v.append(t)
            i = i + 1
        v.append(v[0])
        if v[n].inner.size() != 1 or v[n].x != 7:
            return n
        if v[n].inner[0] != 5:
            return n
        n = n + 1
    return 0
