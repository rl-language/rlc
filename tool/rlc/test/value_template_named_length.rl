# RUN: rlc %s -o %t
# RUN: %t%exeext

const N = 2

cls<Int K, Int[K] Items> Box:
    Bool used

using Pair = Box<N, [1, 2]>

fun<Int K, Int[K] Items> last(Box<K, Items> box) -> Int:
    return Items[K - 1]

fun main() -> Int:
    let pair : Pair
    return last(pair) - 2
