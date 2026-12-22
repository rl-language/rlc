# RUN: rlc %s -o %t -i %stdlib --sanitize
# RUN: %t%exeext | FileCheck %s
# RUN: rlc --interpret %s -i %stdlib | FileCheck %s

# A vector assigned or appended to itself keeps its elements, including the
# ones that own memory.

import serialization.print
import collections.vector
import string

fun main() -> Int:
    let numbers : Vector<Int>
    numbers.append(7)
    numbers.append(8)
    numbers = numbers
    # CHECK: {{^}}[7, 8]{{$}}
    print(numbers)
    numbers.append_all(numbers)
    # CHECK-NEXT: {{^}}[7, 8, 7, 8]{{$}}
    print(numbers)

    let words : Vector<String>
    words.append("first"s)
    words.append("second"s)
    words = words
    words.append_all(words)
    # CHECK-NEXT: {{^}}["first", "second", "first", "second"]{{$}}
    print(words)

    # the elements are copies
    words.get(0).append(" changed")
    # CHECK-NEXT: {{^}}["first changed", "second", "first", "second"]{{$}}
    print(words)

    # reserving memory does not change the elements
    numbers.reserve_more(100)
    # CHECK-NEXT: {{^}}[7, 8, 7, 8]{{$}}
    print(numbers)

    # a shorter vector replaces all the elements
    let short : Vector<String>
    short.append("only"s)
    words = short
    short.get(0).append(" one")
    # CHECK-NEXT: {{^}}["only"]{{$}}
    print(words)
    return 0
