# RUN: rlc %s -i %stdlib --type-checked -o %t.mlir
# RUN: FileCheck %s --check-prefix=IR --input-file %t.mlir
# IR-DAG: #rlc.name_literal<"Counter", "read">
# IR-DAG: #rlc.name_literal<"Other", "read">
# IR-DAG: #rlc.name_literal<"", "read">
# RUN: rlc %s -i %stdlib -o %t 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --interpret
# RUN: rlc %s -i %stdlib --format > %t.rl
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -
# RUN: rlc %t.rl -i %stdlib --interpret
# CHECK: remark: Ask<Counter::read>

import string

cls<Function F> Ask:
    Bool unused

cls Counter:
    Int value

    fun read() -> Int:
        return self.value

    fun add(Int amount) {amount > 0}:
        self.value = self.value + amount

cls Other:
    Bool value

    fun read() -> Bool:
        return self.value

fun read(Int c) -> Int:
    return c + 10

using Get = Ask<Counter::read>

fun<Function F> member(Ask<F> ask) -> Bool:
    return function_is_member(F)

fun<Function F> inspect_read(Ask<F> ask) -> Bool:
    if s(function_name(F)) != "read":
        return false
    return counter_signature(F)

fun counter_signature(type F) -> Bool:
    let count = 0
    for A in function_inputs(F):
        if !(A is Counter):
            return false
        count = count + 1
    return count == 1 and function_result(F) is Int

fun<Function F> allowed(Ask<F> ask, Counter c, Int amount) -> Bool:
    return can F(c, amount)

fun<Function F> change(Ask<F> ask, Counter c, Int amount):
    F(c, amount)

fun<Function F, T> check(Ask<F> ask, T item) -> Bool:
    let result = F(item)
    if result is Bool:
        return result
    if result is Int:
        return result == 5
    return false

fun main() -> Int:
    static_print(type Get)
    let getter : Get
    let other : Ask<Other::read>
    let free : Ask<read>
    let add : Ask<Counter::add>
    let c : Counter
    let o : Other
    o.value = true
    if !member(getter) or !member(other) or member(free):
        return 1
    if !inspect_read(getter) or inspect_read(other) or inspect_read(free):
        return 2
    if allowed(add, c, 0) or !allowed(add, c, 5):
        return 3
    change(add, c, 5)
    if !check(getter, c) or check(free, 0) or !check(other, o):
        return 4
    return 0
