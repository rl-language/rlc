# RUN: rlc %s -o %t -i %stdlib 2> %t.log
# RUN: FileCheck %s < %t.log
# RUN: FileCheck %s --check-prefix=TEMPLATE < %t.log
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib 2>/dev/null > %t.rl
# RUN: rlc %t.rl --format -i %stdlib 2>/dev/null | diff %t.rl -
# RUN: FileCheck %s --check-prefix=FORMAT --input-file %t.rl

import collections.vector

cls Point:
    Int x
    Float y

cls Board:
    Point origin
    Bool[3] flags
    Vector<Int> cells

# FORMAT: {{^}}fun field_type(type T, Int i) -> type:{{$}}
fun field_type(type T, Int i) -> type:
    # FORMAT: {{^}}  let F = field_types(T)[i]{{$}}
    let F = field_types(T)[i]
    return F

fun count_ints(type T) -> Int:
    let count = 0
    let i = 0
    while i < field_count(T):
        if field_types(T)[i] is Int:
            count = count + 1
        i = i + 1
    return count

# the name of the first field whose type is a class
fun first_class_field(type T) -> StringLiteral:
    let i = 0
    while i < field_count(T):
        if is_point(field_types(T)[i]):
            return field_names(T)[i]
        i = i + 1
    return "none"

fun is_point(type T) -> Bool:
    return T is Point

fun<T> describe(T value) -> Int:
    # each instantiation prints the fields of its type
    # TEMPLATE-DAG: compile_time_reflection.rl:[[# @LINE + 2]]:5: remark: ["x", "y"]
    # TEMPLATE-DAG: compile_time_reflection.rl:[[# @LINE + 1]]:5: remark: ["origin", "flags", "cells"]
    static_print(field_names(T))
    return count_ints(T)

fun main() -> Int:
    # CHECK: compile_time_reflection.rl:[[# @LINE + 1]]:5: remark: ["x", "y"]
    static_print(field_names(Point))
    # CHECK: compile_time_reflection.rl:[[# @LINE + 1]]:5: remark: [Point, Bool[3], Vector<Int>]
    static_print(field_types(Board))
    # CHECK: compile_time_reflection.rl:[[# @LINE + 1]]:5: remark: Bool[3]
    static_print(field_types(Board)[1])
    # CHECK: compile_time_reflection.rl:[[# @LINE + 1]]:5: remark: Vector<Int>
    static_print(type_name(type Vector<Int>))
    # CHECK: compile_time_reflection.rl:[[# @LINE + 1]]:5: remark: Float
    static_print(type field_type(Point, 1))
    # CHECK: compile_time_reflection.rl:[[# @LINE + 1]]:5: remark: origin
    static_print(first_class_field(Board))
    # CHECK: compile_time_reflection.rl:[[# @LINE + 1]]:5: remark: none
    static_print(first_class_field(Point))

    let p : field_type(Board, 0)
    p.x = 3
    # FORMAT: {{^}}  let name = type_name(Point){{$}}
    let name = type_name(Point)
    let b : Board
    if p.x != 3 or field_count(Point) != 2 or describe(p) != 1:
        return 1
    if describe(b) != 0:
        return 2
    return 0
