# RUN: rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib 2>/dev/null > %t.rl
# RUN: rlc %t.rl --format -i %stdlib 2>/dev/null | diff %t.rl -
# RUN: FileCheck %s --check-prefix=FORMAT --input-file %t.rl

cls<T> Box:
    T content

cls Label:
    StringLiteral text
    Int length

# a class with a field holding a type exists only at compile time
# FORMAT: {{^}}cls Visit:{{$}}
cls Visit:
    Int count
    Bool saw_class
    # FORMAT: {{^}}  type last{{$}}
    type last
    # FORMAT: {{^}}  Box<type> first{{$}}
    Box<type> first
    Label label

# functions taking compile time classes are compile time functions, the
# object is passed by reference
fun record(type T, Visit visit):
    if visit.count == 0:
        visit.first.content = T
    visit.count = visit.count + 1
    visit.last = T
    visit.label.text = type_name(T)
    if is_class(T):
        visit.saw_class = true

fun visit_fields(type T) -> Visit:
    let visit : Visit
    for F in field_types(T):
        record(F, visit)
    return visit

fun last_field(type T) -> type:
    let visit = visit_fields(T)
    # FORMAT: {{^}}  let result : type{{$}}
    let result : type
    result = visit.last
    return result

fun first_field(type T) -> type:
    let visit = visit_fields(T)
    let result = visit.first.content
    return result

fun field_count_of(type T) -> Int:
    let visit = visit_fields(T)
    return visit.count

# assigning an object copies it
fun copy_is_independent(type T) -> Int:
    let a : Visit
    let b = a
    record(T, b)
    return a.count

# ordinary classes with fields of simple types can be used too
fun named(type T) -> Label:
    let label : Label
    label.text = type_name(T)
    label.length = 3
    return label

cls Point:
    Int x
    Float y
    Label tag

fun main() -> Int:
    # CHECK: compile_time_classes.rl:[[# @LINE + 1]]:5: remark: Label
    static_print(type last_field(Point))
    # CHECK: compile_time_classes.rl:[[# @LINE + 1]]:5: remark: Int
    static_print(type first_field(Point))
    # CHECK: compile_time_classes.rl:[[# @LINE + 1]]:5: remark: 3
    static_print(field_count_of(Point))
    # CHECK: compile_time_classes.rl:[[# @LINE + 1]]:5: remark: 0
    static_print(copy_is_independent(Int))
    # CHECK: compile_time_classes.rl:[[# @LINE + 1]]:5: remark: Visit{count: 3, saw_class: true, last: Label, first: Box<type>{content: Int}, label: Label{text: "Label", length: 0}}
    static_print(visit_fields(Point))
    # CHECK: compile_time_classes.rl:[[# @LINE + 1]]:5: remark: Label{text: "Bool", length: 3}
    static_print(named(Bool))
    let p : last_field(Point)
    if field_count_of(Point) != 3:
        return 1
    return 0
