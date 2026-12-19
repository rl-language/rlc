# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext

# Template parameters are substituted all at once. They used to be replaced
# one after the other, so names swapped between a template and its uses
# replaced each other.

cls<T, U> Pair:
    T first
    U second

# Pair<U, T> in a template that declares its parameters as U, T
fun<U, T> make(U a, T b) -> Pair<U, T>:
    let p : Pair<U, T>
    p.first = a
    p.second = b
    return p

# the result type of make, instantiated with the parameters of outer
fun<T, U> outer(T a, U b) -> Pair<T, U>:
    return make(a, b)

# a trait with two explicit parameters
trait<A, B, T> Mixes:
    fun mix(T x, A a, B b) -> Bool

fun mix(Int x, Float a, Bool b) -> Bool:
    return b

fun main() -> Int:
    let p = make(3, true)
    if !p.second or p.first != 3:
        return 1
    let q = outer(4, false)
    if q.second or q.first != 4:
        return 2
    if !(3 is Mixes<Float, Bool>):
        return 3
    if 3 is Mixes<Bool, Float>:
        return 4
    return 0
