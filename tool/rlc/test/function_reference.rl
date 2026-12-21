# RUN: rlc %s -i %stdlib -o %t 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --format > %t.rl
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -
# CHECK: remark: Ref<inc>

cls<Function F> Ref:
    Bool unused

fun inc(Int x) -> Int:
    return x + 1

using Inc = Ref<inc>

fun<Function F> name(Ref<F> item) -> StringLiteral:
    return function_name(F)

fun<Function F> check(Ref<F> item) -> Bool:
    return valid(F)

fun valid(type F) -> Bool:
    for A in function_inputs(F):
        if !(A is Int):
            return false
    return function_result(F) is Int

fun main() -> Int:
    let item : Inc
    static_print(type Inc)
    if !check(item):
        return 1
    let label = name(item)
    return 0
