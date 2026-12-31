# When the branch that an if takes is known, what follows a return is dropped,
# and the templates that it calls are not instantiated.
# RUN: rlc %s -i %stdlib --ir -o %t.ll
# RUN: FileCheck %s < %t.ll
# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext

# CHECK-NOT: define {{.*}}not_instantiated
# CHECK: define {{.*}}rl_instantiated__double
# CHECK-NOT: define {{.*}}not_instantiated

import string

fun<T> not_instantiated(T value) -> Int:
    return 100

fun<T> instantiated(T value) -> Int:
    return 10

fun<T> after_if(T value) -> Int:
    if value is Int:
        return 1
    return not_instantiated(value)

fun<T> after_if_else(T value, Bool flag) -> Int:
    if value is Int:
        if flag:
            return 2
        else:
            return 3
    return not_instantiated(value)

# The string is destroyed also when what follows is dropped.
fun<T> after_field(T value) -> Int:
    let text = "owned"s
    for field of value:
        if field is Int:
            return field + text.size()
    return not_instantiated(value)

fun<T> after_break(T value) -> Int:
    let i = 0
    while true:
        i = i + 1
        if value is Int:
            break
        i = i + not_instantiated(value)
    return i

fun<T> after_continue(T value) -> Int:
    let i = 0
    while i < 5:
        i = i + 1
        if value is Int:
            continue
        i = i + not_instantiated(value)
    return i

# Only one of the two ways returns.
fun<T> can_continue(T value, Bool flag) -> Int:
    if value is Float:
        if flag:
            return 4
    return instantiated(value)

fun<T> without_result(T value, Int result):
    result = 7
    if value is Int:
        return
    result = not_instantiated(value)

cls Two:
    Int first
    Int second

act steps() -> Steps:
    act first(Int x)
    if x == 1:
        return
    act second(Int y)

fun main() -> Int:
    let two : Two
    two.first = 6
    let result = 0
    without_result(1, result)
    if after_if(1) != 1 or after_if_else(1, true) != 2 or after_if_else(1, false) != 3:
        return 1
    if after_field(two) != 11 or after_break(1) != 1 or after_continue(1) != 5:
        return 2
    if can_continue(1.0, true) != 4 or can_continue(1.0, false) != 10 or result != 7:
        return 3
    let state = steps()
    state.first(1)
    if !state.is_done():
        return 4
    return 0
