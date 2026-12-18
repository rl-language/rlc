# RUN: rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib 2>/dev/null > %t.rl
# RUN: rlc %t.rl --format -i %stdlib 2>/dev/null | diff %t.rl -
# RUN: FileCheck %s --check-prefix=FORMAT --input-file %t.rl

fun triangle(type T, Int n) -> Int:
    # FORMAT: {{^}}  let total = 0{{$}}
    let total = 0
    let i = 0
    # FORMAT: {{^}}  while i < n:{{$}}
    while i < n:
        # FORMAT: {{^}}    i = i + 1{{$}}
        i = i + 1
        total = total + i
    return total

# returning from inside a loop
fun first_power_above(type T, Int limit) -> Int:
    let power = 1
    while true:
        if power > limit:
            return power
        power = power * 2
    return 0

fun label(type T, Int n) -> StringLiteral:
    let text = "small"
    if n > 10:
        text = "big"
    return text

# variables holding types and Int variables can be used as types
fun row(type T, Int n) -> type:
    let size = n * 2
    # FORMAT: {{^}}  let Element = T{{$}}
    let Element = T
    if size > 4:
        Element = Bool
    return Element[size]

fun copies(type T) -> Int:
    let a = 1
    let b = a
    b = 5
    return a

fun main() -> Int:
    # CHECK: compile_time_locals.rl:[[# @LINE + 1]]:5: remark: 55
    static_print(triangle(Int, 10))
    # CHECK: compile_time_locals.rl:[[# @LINE + 1]]:5: remark: 128
    static_print(first_power_above(Int, 100))
    # CHECK: compile_time_locals.rl:[[# @LINE + 1]]:5: remark: big
    static_print(label(Int, 20))
    # CHECK: compile_time_locals.rl:[[# @LINE + 1]]:5: remark: Int[4]
    static_print(type row(Int, 2))
    # CHECK: compile_time_locals.rl:[[# @LINE + 1]]:5: remark: Bool[6]
    static_print(type row(Int, 3))
    # CHECK: compile_time_locals.rl:[[# @LINE + 1]]:5: remark: 1
    static_print(copies(Int))

    let values : row(Int, 2)
    values[3] = 7
    if values[3] != 7 or triangle(Int, 4) != 10:
        return 1
    return 0
