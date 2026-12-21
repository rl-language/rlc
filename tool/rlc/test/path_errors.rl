# RUN: split-file %s %t
# RUN: not rlc %t/field.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=FIELD
# RUN: not rlc %t/index.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=INDEX
# FIELD: error: no field 'missing' on Stats
# INDEX: error: cannot index Int in Path
# RUN: not rlc %t/steps.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=STEPS
# STEPS: error: path_steps requires a Path

#--- field.rl
cls Stats:
    Int ammo

map present:
    Stats.missing -> Bool

#--- index.rl
cls Stats:
    Int ammo

map present:
    for<I> Stats.ammo[I] -> Bool

#--- steps.rl
cls Stats:
    Int ammo

cls<Steps...> Wrap:
    Steps steps...

fun steps_of(type T) -> type:
    return Wrap<path_steps(T)...>

fun main() -> Int:
    let steps : steps_of(Stats)
    return 0
