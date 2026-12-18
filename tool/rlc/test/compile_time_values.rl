# RUN: rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib 2>/dev/null > %t.rl
# RUN: rlc %t.rl --format -i %stdlib 2>/dev/null | diff %t.rl -
# RUN: FileCheck %s --check-prefix=FORMAT --input-file %t.rl

import collections.vector

trait<T> Doubles:
    fun double(T self) -> T

fun double(Int x) -> Int:
    return x * 2

using Number = Int

# FORMAT: {{^}}fun is_number(type T) -> Bool:{{$}}
fun is_number(type T) -> Bool:
    return T is Int or T is Float

# FORMAT: {{^}}fun count(type T, Int base) -> Int:{{$}}
fun count(type T, Int base) -> Int:
    # FORMAT: {{^}}  if is_number(T):{{$}}
    if is_number(T):
        return base * 2
    else if T is Doubles:
        return base * 3
    return base + 1

# Int parameters can be used as array sizes
fun grid(type T, Int n) -> type:
    return T[n]

# FORMAT: {{^}}fun label(type T) -> StringLiteral:{{$}}
fun label(type T) -> StringLiteral:
    if T is Doubles:
        return "doubles"
    return "other"

fun scale(type T, Float factor, Bool negate) -> Float:
    if negate:
        return -factor * 2.0
    return factor * 2.0

fun main() -> Int:
    # CHECK: compile_time_values.rl:[[# @LINE + 2]]:5: remark: true
    # FORMAT: {{^}}  static_print(is_number(Int)){{$}}
    static_print(is_number(Int))
    # CHECK: compile_time_values.rl:[[# @LINE + 2]]:5: remark: false
    # FORMAT: {{^}}  static_print(is_number(type Vector<Int>)){{$}}
    static_print(is_number(type Vector<Int>))
    # CHECK: compile_time_values.rl:[[# @LINE + 1]]:5: remark: 40
    static_print(count(Number, 20))
    # CHECK: compile_time_values.rl:[[# @LINE + 1]]:5: remark: 61
    static_print(count(Bool, 60))
    # CHECK: compile_time_values.rl:[[# @LINE + 1]]:5: remark: doubles
    static_print(label(Int))
    # CHECK: compile_time_values.rl:[[# @LINE + 2]]:5: remark: Bool[3]
    # FORMAT: {{^}}  static_print(type grid(Bool, 3)){{$}}
    static_print(type grid(Bool, 3))
    # CHECK: compile_time_values.rl:[[# @LINE + 1]]:5: remark: -3.0
    static_print(scale(Int, 1.5, true))

    let g : grid(Int, 4)
    g[3] = 7
    # FORMAT: {{^}}  let c = count(Float, 21){{$}}
    let c = count(Float, 21)
    let s = label(Bool)
    if c != 42 or g[3] != 7:
        return 1
    if scale(Int, 2.0, false) != 4.0:
        return 2
    return 0
