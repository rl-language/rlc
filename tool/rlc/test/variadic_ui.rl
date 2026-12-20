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

fun to_py_ui(type T) -> type:
    let fields = field_types(T)
    return Container<T, to_py_ui(fields)...>

fun to_py_ui(type<Int> T) -> type:
    return Number

fun to_py_ui(type<Bool> T) -> type:
    return Checkbox

fun<T, Int N> to_py_ui(type<T[N]> V) -> type:
    return Row<to_py_ui(T), N>

# CHECK: remark: Container<Game, {{.*}}Container<Board, Row<Container<BInt<0, 3>, Number>, 9>, Checkbox>, Number>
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
