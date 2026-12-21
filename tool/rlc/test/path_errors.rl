# RUN: split-file %s %t
# RUN: not rlc %t/field.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=FIELD
# RUN: not rlc %t/index.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=INDEX
# FIELD: error: no field 'missing' on Stats
# INDEX: error: cannot index Int in Path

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
