# RUN: split-file %s %t
# RUN: rlc %t/app.rl -i %stdlib -o %t/main 2>&1 | FileCheck %s
# RUN: %t/main%exeext
# RUN: rlc %t/app.rl -i %stdlib --interpret 2>&1 | FileCheck %s
# RUN: rlc %t/backend.rl -i %stdlib --format > %t/formatted.rl
# RUN: FileCheck %s --check-prefix=FMT < %t/formatted.rl
# RUN: rlc %t/formatted.rl -i %stdlib --format | diff %t/formatted.rl -

# FMT: map to_py_ui: # widgets
# FMT-NEXT: Score, Float -> PyLabel # grouped
# FMT-NEXT: # generic rules
# FMT-NEXT: for<T> Vector<T> -> PyList<to_py_ui(T)>
# FMT-NEXT: for<T, Int N> T[N] -> PyRow<to_py_ui(T), N>
# FMT-NEXT: for<T> T -> PyContainer<T, to_py_ui(field_types(T))...>

#--- backend.rl
import collections.vector

using Score = Int

cls PyLabel:
    Int width

cls<T> PyList:
    T element

cls<T, Int N> PyRow:
    T[N] cells

cls<Source, Fields...> PyContainer:
    Fields fields...

map to_py_ui: # widgets
    Score, Float -> PyLabel # grouped
    # generic rules
    for<T> Vector<T> -> PyList<to_py_ui(T)>
    for<T, Int N> T[N] -> PyRow<to_py_ui(T), N>
    for<T> T -> PyContainer<T, to_py_ui(field_types(T))...>

#--- app.rl
import backend

cls Player:
    Int score

cls Game:
    Vector<Player> players
    Float[3] scores
    Bool enabled
    Int count

map to_py_ui:
    Player -> PyLabel

fun to_py_ui(type<Bool> T) -> type:
    return Bool

fun main() -> Int:
    # CHECK: remark: PyContainer<Game, PyList<PyLabel>, PyRow<PyLabel, 3>, Bool, PyLabel>
    static_print(to_py_ui(Game))
    let map : to_py_ui(Game)
    map.fields_1.cells[0].width = 4
    return map.fields_1.cells[0].width - 4
