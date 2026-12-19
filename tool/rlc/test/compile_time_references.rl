# RUN: rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib 2>/dev/null > %t.rl
# RUN: rlc %t.rl --format -i %stdlib 2>/dev/null | diff %t.rl -
# RUN: FileCheck %s --check-prefix=FORMAT --input-file %t.rl

# parameters reference the arguments, assigning them changes the variables
# of the caller
# FORMAT: {{^}}fun bump(type T, Int n):{{$}}
fun bump(type T, Int n):
    n = n + 1

# type parameters can be assigned too
fun widen(type T, Int size):
    if size > 2:
        T = Float

fun bumped_twice(type T, Int start) -> Int:
    let x = start
    bump(T, x)
    bump(T, x)
    return x

fun widened(Int size) -> type:
    let T = Bool
    widen(T, size)
    return T[size]

# functions that return nothing can return early
fun clamp(type T, Int n):
    if n > 10:
        n = 10
        # FORMAT: {{^}}    return{{$}}
        return
    if n < 0:
        n = 0

fun clamped(type T, Int a, Int b) -> Int:
    clamp(T, a)
    clamp(T, b)
    return a * 100 + b

# a declaration copies its value, changing the copy leaves the original
# unchanged
fun copy_is_independent(type T) -> Int:
    let a = 1
    let b = a
    bump(T, b)
    return a

# literals are passed through temporaries
fun literal_argument(type T) -> Int:
    bump(T, 4)
    return 4

fun main() -> Int:
    # CHECK: compile_time_references.rl:[[# @LINE + 1]]:5: remark: 5
    static_print(bumped_twice(Int, 3))
    # CHECK: compile_time_references.rl:[[# @LINE + 1]]:5: remark: Float[3]
    static_print(type widened(3))
    # CHECK: compile_time_references.rl:[[# @LINE + 1]]:5: remark: Bool[2]
    static_print(type widened(2))
    # CHECK: compile_time_references.rl:[[# @LINE + 1]]:5: remark: 1000
    static_print(clamped(Int, 42, -3))
    # CHECK: compile_time_references.rl:[[# @LINE + 1]]:5: remark: 1
    static_print(copy_is_independent(Int))
    let v : widened(3)
    if bumped_twice(Int, 3) != 5 or literal_argument(Int) != 4:
        return 1
    return 0
