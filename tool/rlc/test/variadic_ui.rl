# RUN: rlc %s -i %stdlib --interpret=emit -o %t.py 2>&1 | FileCheck %s
# RUN: python3 %t.py | FileCheck %s --check-prefix=OUTPUT
# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext
# UNSUPPORTED: interpret

import tic_tac_toe

cls<Source, Fields...> Container:
    Fields fields...

cls Number:
    Int width

cls Checkbox:
    Bool on

cls<T, Int N> Row:
    T[N] cells

map to_py_ui:
    Int, Float, String -> Number
    Bool -> Checkbox
    for<T, Int N> T[N] -> Row<to_py_ui(T), N>
    for<T> T -> Container<T, to_py_ui(field_types(T))...>

# CHECK: remark: Container<
# CHECK-NEXT: {{^}}    Game,
# CHECK-NEXT: {{^}}    Number,
# CHECK-NEXT: {{^}}    Container<Board, Row<Container<BInt<0, 3>, Number>, 9>, Checkbox>,
# CHECK-NEXT: {{^}}    Number
# CHECK-NEXT: {{^}}>
# OUTPUT: 42
gen render(Number value):
    """
    print(@value.width@)
    """

fun emit() -> String:
    static_print(to_py_ui(Game))
    let ui : to_py_ui(Game)
    ui.fields_2.width = 42
    return render(ui.fields_2)
