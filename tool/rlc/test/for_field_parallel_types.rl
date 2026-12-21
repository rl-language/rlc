# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext

cls Numbers:
    Int a
    Int b

cls Flags:
    Bool first
    Bool second

fun<A, B> sum_selected(A values, B flags) -> Int:
    let sum = 0
    for name, value, flag of values, flags:
        if flag is Bool:
            if value is Int:
                if flag:
                    sum = sum + value
    return sum

fun main() -> Int:
    let values : Numbers
    values.a = 1
    values.b = 2
    let flags : Flags
    flags.second = true
    return sum_selected(values, flags) - 2
