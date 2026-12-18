# RUN: rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib 2>/dev/null > %t.rl
# RUN: rlc %t.rl --format -i %stdlib 2>/dev/null | diff %t.rl -

cls Point:
    Int x
    Int y

using Shape = Point | Float | Int[2]

cls Board:
    Point[3] points
    Shape shape
    Bool done

# counts the Int values reachable from T
fun ints(type T) -> Int:
    if T is Int:
        return 1
    if is_array(T):
        let E = element_type(T)
        return array_size(T) * ints(E)
    if is_alternative(T):
        let total = 0
        let i = 0
        let options = alternative_types(T)
        while i < alternative_count(T):
            total = total + ints(options[i])
            i = i + 1
        return total
    if is_class(T):
        let total = 0
        let i = 0
        while i < field_count(T):
            total = total + ints(field_types(T)[i])
            i = i + 1
        return total
    return 0

fun innermost(type T) -> type:
    if is_array(T):
        return innermost(element_type(T))
    return T

fun main() -> Int:
    # CHECK: compile_time_type_kinds.rl:[[# @LINE + 1]]:5: remark: 10
    static_print(ints(Board))
    # CHECK: compile_time_type_kinds.rl:[[# @LINE + 1]]:5: remark: [Point, Float, Int[2]]
    static_print(alternative_types(Shape))
    # CHECK: compile_time_type_kinds.rl:[[# @LINE + 1]]:5: remark: 3
    static_print(alternative_count(Shape))
    # array types in expressions need the type keyword
    # CHECK: compile_time_type_kinds.rl:[[# @LINE + 1]]:5: remark: 3
    static_print(array_size(type Int[2][3]))
    # CHECK: compile_time_type_kinds.rl:[[# @LINE + 1]]:5: remark: Int[2]
    static_print(type element_type(Int[2][3]))
    # CHECK: compile_time_type_kinds.rl:[[# @LINE + 1]]:5: remark: Bool
    static_print(type innermost(Bool[2][3][4]))
    # CHECK: compile_time_type_kinds.rl:[[# @LINE + 1]]:5: remark: true
    static_print(is_class(Board))
    # CHECK: compile_time_type_kinds.rl:[[# @LINE + 1]]:5: remark: false
    static_print(is_class(Shape))
    # CHECK: compile_time_type_kinds.rl:[[# @LINE + 1]]:5: remark: true
    static_print(is_alternative(Shape))
    # CHECK: compile_time_type_kinds.rl:[[# @LINE + 1]]:5: remark: false
    static_print(is_array(Board))
    # CHECK: compile_time_type_kinds.rl:[[# @LINE + 1]]:5: remark: true
    static_print(is_array(type Point[2]))
    let p : element_type(Point[4])
    p.y = 2
    if array_size(type Int[5]) != 5:
        return 1
    return p.y - 2
