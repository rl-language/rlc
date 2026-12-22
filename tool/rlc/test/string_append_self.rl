# RUN: rlc %s -o %t -i %stdlib --sanitize
# RUN: %t%exeext | FileCheck %s
# RUN: rlc --interpret %s -i %stdlib | FileCheck %s

# Appending copies the text that the string had before the call, even when it
# is appended to itself, and keeps the null terminator.

import serialization.print
import string

fun main() -> Int:
    let text = "abc"s
    text.append(text)
    # CHECK: {{^}}abcabc{{$}}
    print(text)
    text.append(text)
    # CHECK-NEXT: {{^}}abcabcabcabc{{$}}
    print(text)
    if text.size() != 12 or text.get(12) != '\0':
        return 1

    let empty : String
    empty.append(empty)
    empty.append("")
    empty.append(""s)
    if empty.size() != 0 or empty.get(0) != '\0':
        return 2

    # long enough to grow the memory of the string many times
    let long : String
    let index = 0
    while index != 100:
        long.append("0123456")
        long.append("789"s)
        long.append('.')
        index = index + 1
    if long.size() != 1100 or long.get(1100) != '\0':
        return 3
    index = 0
    while index != 100:
        if long.get(index * 11 + 9) != '9' or long.get(index * 11 + 10) != '.':
            return 4
        index = index + 1

    # CHECK-NEXT: {{^}}done{{$}}
    print("done"s)
    return 0
