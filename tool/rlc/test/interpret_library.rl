# RUN: rm -rf %t && split-file %s %t
# RUN: cd %t && rlc run.rl -i %stdlib --interpret | FileCheck run.rl
# RUN: cd %t && rlc run.rl -o %t/exec%exeext -i %stdlib && %t/exec%exeext | FileCheck run.rl
# RUN: cd %t && not rlc bounds.rl -i %stdlib --interpret=diagnose 2>&1 | FileCheck bounds.rl
# RUN: cd %t && not rlc back.rl -i %stdlib --interpret=diagnose 2>&1 | FileCheck back.rl
# RUN: cd %t && rlc own.rl -i %stdlib --interpret | FileCheck own.rl

# The interpreter runs some functions of Vector and String by itself. They do
# the same as the compiled ones.

#--- run.rl
import serialization.print
import collections.vector
import string

cls Named:
    String name
    Vector<Int> numbers

fun main() -> Int:
    # an element of a vector that has to grow for it
    let v : Vector<Int>
    v.append(7)
    v.append(v.get(0))
    v.append(v.get(1))
    v.get(1) = 5
    # CHECK: [7, 5, 7]
    print(v)
    # CHECK-NEXT: 3
    print(v.size())

    # copies are independent
    let w = v
    w.append(9)
    w.back() = 8
    # CHECK-NEXT: [7, 5, 7]
    print(v)
    # CHECK-NEXT: [7, 5, 7, 8]
    print(w)

    # into more memory, into less, into itself and from an empty one
    v = w
    v = v
    # CHECK-NEXT: [7, 5, 7, 8]
    print(v)
    let one : Vector<Int>
    one.append(1)
    v = one
    # CHECK-NEXT: [1]
    print(v)
    v.resize(3)
    # CHECK-NEXT: [1, 0, 0]
    print(v)
    let none : Vector<Int>
    v = none
    none = v
    # CHECK-NEXT: [] []
    print(to_string(v) + " "s + to_string(none))
    one.reserve_more(-3)
    one.reserve_more(10)
    # CHECK-NEXT: [1]
    print(one)

    # other scalars
    let floats : Vector<Float>
    floats.append(1.5)
    floats.resize(2)
    # CHECK-NEXT: [1.5{{0*}}, 0.0{{0*}}]
    print(floats)
    let bools : Vector<Bool>
    bools.append(true)
    bools.resize(2)
    # CHECK-NEXT: [true, false]
    print(bools)

    # elements that own memory
    let named : Named
    named.name = "one"s
    named.numbers.append(3)
    let list : Vector<Named>
    list.append(named)
    list.append(list.get(0))
    list.get(1).name.append("!")
    let other = list
    other.get(0).numbers.append(4)
    # CHECK-NEXT: [{name: "one", numbers: [3]}, {name: "one!", numbers: [3]}]
    print(list)
    # CHECK-NEXT: [{name: "one", numbers: [3, 4]}, {name: "one!", numbers: [3]}]
    print(other)

    # strings, also appended to themselves
    let text = "ab"s
    text.append(text)
    text.append(text.get(1))
    text.append(text)
    # CHECK-NEXT: ababbababb 10
    print(text + " "s + to_string(text.size()))
    text.append("")
    text.append(""s)
    # what follows the bytes of a letter, and those above 127
    text = "caffè"s
    # CHECK-NEXT: caffè 6 true false
    print(text + " "s + to_string(text.size()) + " "s + to_string(text == "caffè"s) + " "s + to_string(text == "caffe"s))
    # CHECK-NEXT: true false false false
    print(to_string(text.equal("caffè")) + " "s + to_string(text.equal("caff")) + " "s + to_string(text.equal("caffèe")) + " "s + to_string(text.equal("")))
    let empty : String
    # CHECK-NEXT: true true 0
    print(to_string(empty.equal("")) + " "s + to_string(empty == ""s) + " "s + to_string(empty.size()))
    empty.append('\0')
    # CHECK-NEXT: false 1
    print(to_string(empty.equal("")) + " "s + to_string(empty.size()))
    return 0

#--- bounds.rl
import collections.vector

fun main() -> Int:
    let v : Vector<Int>
    v.append(1)
    # CHECK: out of bound vector access
    return v.get(1)

#--- back.rl
import collections.vector

fun main() -> Int:
    let v : Vector<Int>
    # CHECK: out of bound vector access
    return v.back()

#--- own.rl
import serialization.print

# the functions of other classes are interpreted
cls Pile:
    Int _data
    Int _size
    Int _capacity

    fun size() -> Int:
        return 40 + self._size

    fun append(Int more):
        self._size = self._size + (more * 2)

fun main() -> Int:
    let pile : Pile
    pile.append(1)
    # CHECK: 42
    print(pile.size())
    return 0
