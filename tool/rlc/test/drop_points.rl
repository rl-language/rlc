# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s --match-full-lines

# Values are destroyed where their lifetime ends: temporaries after the
# statement that uses them, locals at the end of their block, at a break
# and at a return. The interpreter runs the same destructors.

import serialization.print
import collections.vector

cls Noisy:
    Int id

    fun drop():
        print(self.id + 1000)

fun make(Int id) -> Noisy:
    let n : Noisy
    n.id = id
    return n

fun id_of(Noisy n) -> Int:
    return n.id

fun main() -> Int:
    # CHECK: 1001
    let a = make(1)
    let i = 0
    # CHECK-NEXT: 1010
    # CHECK-NEXT: 1010
    # CHECK-NEXT: 1011
    # CHECK-NEXT: 1011
    while i < 2:
        let b = make(10 + i)
        i = i + 1
        if i == 2:
            break
    # CHECK-NEXT: 1005
    # CHECK-NEXT: 5
    # CHECK-NEXT: 1005
    print(id_of(make(5)))
    # CHECK-NEXT: 1006
    # CHECK-NEXT: 1006
    # CHECK-NEXT: six
    if id_of(make(6)) == 6:
        print("six")
    # CHECK-NEXT: 1007
    # CHECK-NEXT: 1007
    let v : Vector<Noisy>
    v.append(make(7))
    # CHECK-NEXT: end
    # CHECK-NEXT: 1001
    # CHECK-NEXT: 1007
    print("end")
    return 0
