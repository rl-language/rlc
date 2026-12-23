# RUN: rlc %s -o %t -i %stdlib --sanitize
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --interpret

# An empty vector owns no memory, and a copy goes in the memory at hand when it
# fits. What was there before must be released and must not be seen again.

import collections.vector

cls Shelf:
    Vector<Int> numbers
    Vector<Vector<Int>> rows

fun filled(Int count) -> Shelf:
    let shelf : Shelf
    let i = 0
    while i != count:
        shelf.numbers.append(i)
        shelf.rows.append(shelf.numbers)
        i = i + 1
    return shelf

fun same(Shelf shelf, Int count) -> Bool:
    if shelf.numbers.size() != count or shelf.rows.size() != count:
        return false
    let i = 0
    while i != count:
        if shelf.numbers[i] != i or shelf.rows[i].size() != i + 1 or shelf.rows[i].back() != i:
            return false
        i = i + 1
    return true

fun main() -> Int:
    let empty : Shelf
    if empty.numbers._capacity != 0 or empty.rows._capacity != 0:
        return 1
    let copy : Shelf
    copy = empty
    if copy.rows._capacity != 0 or !same(copy, 0):
        return 2
    # larger, smaller, the same size and itself
    copy = filled(9)
    let room = copy.rows._capacity
    if !same(copy, 9):
        return 3
    copy = filled(4)
    if !same(copy, 4) or copy.rows._capacity != room:
        return 4
    copy = filled(9)
    copy = copy
    if !same(copy, 9) or copy.rows._capacity != room:
        return 5
    # what is left out is new when the vector grows again
    copy = filled(2)
    copy.rows.resize(5)
    if copy.rows.size() != 5 or !copy.rows[2].empty() or !copy.rows[4].empty():
        return 6
    # a row takes the value of another one, longer or shorter
    copy = filled(5)
    copy.rows[0] = copy.rows[4]
    copy.rows[3] = copy.rows[1]
    if copy.rows[0].size() != 5 or copy.rows[3].size() != 2:
        return 7
    copy = empty
    copy.rows.append_all(empty.rows)
    copy.rows.reserve_more(0)
    copy.rows.clear()
    if !same(copy, 0):
        return 8
    copy.rows.append(copy.numbers)
    copy.rows.append_all(copy.rows)
    if copy.rows.size() != 2:
        return 9
    return 0
