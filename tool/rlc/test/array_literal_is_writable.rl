# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# RUN: rlc %s -o %t -i %stdlib -O2
# RUN: %t%exeext
# RUN: rlc %s --interpret -i %stdlib

# Lists of constants can be written to like the others, and each evaluation
# gives a new array.

fun in_variable(Int k) -> Int:
    let p = [1, 2, 3, 4]
    p[k] = 7
    return p[0] + p[1] + p[2] + p[3]

fun set_first(Int[3] list) -> Int:
    list[0] = list[0] + 10
    return list[0]

fun make() -> Int[3]:
    return [1, 2, 3]

fun nested() -> Int:
    let p = [[1, 2], [3, 4]]
    p[1][0] = 9
    return p[0][0] + p[1][0]

act keep() -> Keep:
    frm list = [true, false]
    act set(Int at)
    list[at] = !list[at]

fun main() -> Int:
    if in_variable(1) != 15 or in_variable(2) != 14:
        return 1
    if set_first([1, 2, 3]) != 11 or set_first([1, 2, 3]) != 11:
        return 2
    let made = make()
    made[2] = 0
    if made[2] != 0 or make()[2] != 3:
        return 3
    if nested() != 10 or nested() != 10:
        return 4
    let frame = keep()
    frame.set(0)
    if frame.list[0] or frame.list[1]:
        return 5
    return 0
