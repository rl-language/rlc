# RUN: rlc %s -o %t -i %stdlib && %t%exeext
# RUN: rlc --interpret %s -i %stdlib

# A template can pass an array whose size is its own template parameter to
# another template that names its size parameter the same way.

cls<S, Int C> Grid:
    Bool unused

fun<T, Int N> size(T[N] value) -> Int:
    return N

fun<T, Int N> same_size(T[N] a, T[N] b) -> Int:
    return N

fun<T, Int N> forward(T[N] value) -> Int:
    return size(value)

fun<T, Int N, Int C> with_extra(Grid<T[N], C> kind, T[N] value) -> Int:
    return size(value) * 10 + C

fun<T, Int N> twice(T[N] value) -> Int:
    return same_size(value, value)

fun main() -> Int:
    let nine : Int[9]
    let four : Bool[4]
    let grid : Grid<Int[9], 3>
    if forward(four) != 4:
        return 1
    if with_extra(grid, nine) != 93:
        return 2
    if twice(nine) != 9:
        return 3
    return 0
