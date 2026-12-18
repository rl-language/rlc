# RUN: rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib 2>/dev/null > %t.rl
# RUN: rlc %t.rl --format -i %stdlib 2>/dev/null | diff %t.rl -
# RUN: FileCheck %s --check-prefix=FORMAT --input-file %t.rl

cls Point:
    Int x
    Float y

using Shape = Point | Int[2]

cls Board:
    Point[3] points
    Shape shape
    Bool done

# the number of Int values stored in a T
fun ints(type T) -> Int:
    if T is Int:
        return 1
    if is_array(T):
        return array_size(T) * ints(element_type(T))
    let total = 0
    if is_class(T):
        # FORMAT: {{^}}    for F in field_types(T):{{$}}
        for F in field_types(T):
            total = total + ints(F)
    if is_alternative(T):
        let options = alternative_types(T)
        for A in options:
            total = total + ints(A)
    return total

fun has_field(type T, StringLiteral wanted) -> Bool:
    for name in field_names(T):
        if name == wanted:
            return true
    return false

fun first_non_int(type T) -> type:
    for F in field_types(T):
        if F is Int:
            # FORMAT: {{^}}      continue{{$}}
            continue
        return F
    return Bool

fun count_until_bool(type T) -> Int:
    let n = 0
    for F in field_types(T):
        if F is Bool:
            # FORMAT: {{^}}      break{{$}}
            break
        n = n + 1
    return n

# break and continue apply to the innermost loop
fun nested(type T) -> Int:
    let n = 0
    let i = 0
    while true:
        i = i + 1
        if i > 3:
            break
        for F in field_types(T):
            if F is Point[3]:
                continue
            n = n + 1
    return n

fun<T> describe(T value) -> Bool:
    return has_field(T, "y")

fun main() -> Int:
    # CHECK: compile_time_for.rl:[[# @LINE + 1]]:5: remark: 6
    static_print(ints(Board))
    # CHECK: compile_time_for.rl:[[# @LINE + 1]]:5: remark: true
    static_print(has_field(Board, "shape"))
    # CHECK: compile_time_for.rl:[[# @LINE + 1]]:5: remark: false
    static_print(has_field(Board, "nope"))
    # CHECK: compile_time_for.rl:[[# @LINE + 1]]:5: remark: Float
    static_print(type first_non_int(Point))
    # CHECK: compile_time_for.rl:[[# @LINE + 1]]:5: remark: 2
    static_print(count_until_bool(Board))
    # CHECK: compile_time_for.rl:[[# @LINE + 1]]:5: remark: 6
    static_print(nested(Board))
    let x : first_non_int(Board)
    x[0].x = 1
    let p : Point
    if !describe(p) or !describe(x[0]):
        return 1
    return x[0].x - 1
