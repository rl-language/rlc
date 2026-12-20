# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib | FileCheck %s

# template arguments and parameters can span several lines

cls<A,
    B> Pair:
    A a
    B b

using P = Pair<
    Int,
    Pair<Float,
         Bool>
>

trait<
    T> Named:
    fun name(T value) -> Int

fun<
    T> first(Pair<T,
                  Int> p) -> T:
    return p.a

fun main() -> Int:
    let p : P
    p.a = 3
    let q : Pair<Int,
                 Int>
    q.a = 4
    if 1 < 2:
        return first(q) - 4 + p.a - 3
    return 1

# CHECK: cls<A, B> Pair:
# CHECK: using P = Pair<Int, Pair<Float, Bool>>
# CHECK: trait<T> Named:
# CHECK: fun<T> first(Pair<T, Int> p) -> T:
# CHECK: let q : Pair<Int, Int>
