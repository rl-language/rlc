# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext

import collections.vector

trait<T> Doubles:
    fun double(T self) -> T

fun double(Int x) -> Int:
    return x * 2

using Number = Int

# maps Int to Float and wraps any other type in a vector
fun storage(type T) -> type:
    if T is Int:
        return Float
    return Vector<T>

fun nested(type T) -> type:
    return storage(storage(T))

fun pick(type First, type Second) -> type:
    if First is Bool or Second is Bool:
        return Bool
    else if !(First is Doubles):
        return Second
    return First

fun is_alternative(type T) -> type:
    if T is Alternative:
        return Int
    return Bool

fun takes(storage(Int) x) -> storage(Int):
    return x + 1.0

fun main() -> Int:
    let x : storage(Int)
    x = 2.5
    if takes(x) != 3.5:
        return 1

    let v : storage(Bool)
    v.append(true)
    if v.size() != 1:
        return 2

    let n : nested(Int)
    n.append(1.0)
    if n.size() != 1:
        return 3

    let b : pick(Int, Bool)
    b = true
    let i : pick(Int, Float)
    i = 3
    let f : pick(Float, Float)
    f = 1.5
    if !b or i != 3 or f != 1.5:
        return 4

    let a : storage(Number)
    a = 0.5
    let alt : is_alternative(Int | Bool)
    alt = 4
    let noAlt : is_alternative(Int)
    noAlt = true
    if a != 0.5 or alt != 4 or !noAlt:
        return 5
    return 0
