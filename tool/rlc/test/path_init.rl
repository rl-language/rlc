# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --flattened -o - | FileCheck %s

# Paths hold no data, so they need no init function, not even as members.
# CHECK-NOT: rlc.flat_fun "init" {{.*}}!Path

cls Unit:
    Int hp
    Int moves

cls<Paths...> Selected:
    Paths paths...

fun selected_type(type C) -> type:
    return Selected<field_paths(C)...>

fun main() -> Int:
    let selected : selected_type(Path<Unit>)
    let fields = 0
    for path of selected:
        fields = fields + 1
    return fields - 2
