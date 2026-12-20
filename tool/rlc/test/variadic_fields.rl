# RUN: rlc %s -i %stdlib -o %t 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --interpret 2>&1 | FileCheck %s
# RUN: rlc %s -i %stdlib --format > %t.rl
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -

cls<T...> Tuple:
    T elements...

fun<T...> count(Tuple<T...> tuple) -> Int:
    let n = 0
    for name, value of tuple:
        n = n + 1
    return n

fun<T...> forward(Tuple<T...> value) -> Tuple<T...>:
    return value

fun main() -> Int:
    let value : Tuple<Int, Bool, Float>
    # CHECK: remark: [Int, Bool, Float]
    static_print(field_types(type Tuple<Int, Bool, Float>))
    value.elements_0 = 5
    let copy = forward(value)
    if copy.elements_0 != 5:
        return 1
    let empty : Tuple<>
    return count(value) + count(empty) - 3
