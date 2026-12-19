# RUN: rlc --interpret %s -i %stdlib | FileCheck %s
# RUN: rlc %s -o %t -i %stdlib && %t%exeext | FileCheck %s

import serialization.print
import collections.vector
import collections.dictionary

const offset = 10
const primes = make_primes()

fun make_primes() -> Int[4]:
    let result = [2, 3, 5, 7]
    return result

cls Point:
    Int x
    Float y

    fun norm() -> Float:
        return float(self.x) * float(self.x) + self.y * self.y

using Shape = Point | Int[3]

fun fib(Int n) -> Int:
    if n < 2:
        return n
    return fib(n - 1) + fib(n - 2)

fun describe(Shape shape) -> String:
    if shape is Point:
        return to_string(shape.norm())
    let s : String
    if shape is Int[3]:
        s.append(to_string(shape[0] + shape[1] + shape[2]))
    return s

fun increment(Int x):
    x = x + 1

fun main() -> Int:
    # CHECK: 55
    print(fib(10))

    let total = 0
    let index = 0
    while index < 4:
        total = total + primes[index]
        index = index + 1
    # CHECK-NEXT: 27
    print(total + offset)

    let p : Point
    p.x = 3
    p.y = 4.0
    let shape : Shape
    shape = p
    # CHECK-NEXT: 25.000000
    print(describe(shape))
    let triple : Int[3]
    triple[0] = 1
    triple[1] = 2
    triple[2] = 4
    shape = triple
    # CHECK-NEXT: 7
    print(describe(shape))

    let values : Vector<Int>
    let i = 0
    while i < 100:
        values.append(i * i)
        i = i + 1
    # CHECK-NEXT: 9801
    print(values.get(99))

    let names : Dict<String, Int>
    names.insert("one"s, 1)
    names.insert("two"s, 2)
    # CHECK-NEXT: 2
    print(names.get("two"s))

    # arguments are passed by reference
    let counter = 0
    increment(counter)
    increment(counter)
    # CHECK-NEXT: 2
    print(counter)

    let byte : Byte
    byte = byte(127)
    byte = byte + byte(1)
    # CHECK-NEXT: -128
    print(byte)

    let text = "hello"s
    text.append(" world")
    # CHECK-NEXT: hello world
    print(text)
    return 0
