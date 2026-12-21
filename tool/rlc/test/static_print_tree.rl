# RUN: rlc %s -o %t --type-checked 2>&1 | FileCheck %s

# types that do not fit in 80 columns are printed as a tree, one argument
# per line, both when written as a type and when computed by a type map

cls Face:
    StringLiteral text
    Int color

cls<Int N, Face[N] Faces> Cell:
    Bool unused

cls<Kinds...> Column:
    Kinds children...

using Mark = Cell<[Face{}, Face{text: "crosses", color: 1}, Face{text: "circle", color: 2}]>

map shown:
    Int -> Mark
    for<T> T -> Column<shown(field_types(T))...>

cls Board:
    Int first
    Int second

fun show() -> Int:
    static_print(type Mark)
    static_print(shown(Board))
    static_print(type Cell<[Face{}]>)
    return 0

# CHECK: remark: Cell<
# CHECK-NEXT: {{^}}    3,
# CHECK-NEXT: {{^}}    [Face{}, Face{text: "crosses", color: 1}, Face{text: "circle", color: 2}]
# CHECK-NEXT: {{^}}>

# CHECK: remark: Column<
# CHECK-NEXT: {{^}}    Cell<
# CHECK-NEXT: {{^}}        3,
# CHECK-NEXT: {{^}}        [
# CHECK-NEXT: {{^}}            Face{},
# CHECK-NEXT: {{^}}            Face{text: "crosses", color: 1},
# CHECK-NEXT: {{^}}            Face{text: "circle", color: 2}
# CHECK-NEXT: {{^}}        ]
# CHECK-NEXT: {{^}}    >,
# CHECK-NEXT: {{^}}    Cell<
# CHECK: {{^}}>

# CHECK: remark: Cell<1, [Face{}]>{{$}}
