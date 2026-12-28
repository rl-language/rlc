# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s

# A template can ask whether the function it was given can be called, also when
# that function has no precondition.

import serialization.print

cls<Function F> Named:
    Bool unused

fun half(Int number) -> Int { number % 2 == 0 }:
    return number / 2

fun double(Int number) -> Int:
    return number * 2

fun<Function F> try_call(Named<F> function, Int number) -> Int:
    if can F(number):
        let result = F(number)
        if result is Int:
            return result
    return -1

fun main() -> Int:
    let halved : Named<half>
    let doubled : Named<double>
    # CHECK: 2
    print(try_call(halved, 4))
    # CHECK-NEXT: -1
    print(try_call(halved, 5))
    # CHECK-NEXT: 10
    print(try_call(doubled, 5))
    return 0
