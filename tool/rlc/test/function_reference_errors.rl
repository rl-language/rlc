# RUN: split-file %s %t
# RUN: not rlc %t/unknown.rl -i %stdlib --type-checked -o %t/out 2>&1 | FileCheck %s --check-prefix=UNKNOWN
# RUN: not rlc %t/overload.rl -i %stdlib --type-checked -o %t/out 2>&1 | FileCheck %s --check-prefix=OVERLOAD
# RUN: not rlc %t/template.rl -i %stdlib --type-checked -o %t/out 2>&1 | FileCheck %s --check-prefix=TEMPLATE

#--- unknown.rl
import ui.scene
using Handler = Callback<missing>
# UNKNOWN: unknown free function missing

#--- overload.rl
import ui.scene
fun update(Int i):
    return
fun update(Bool b):
    return
using Handler = Callback<update>
# OVERLOAD: overloaded function update cannot be a template argument

#--- template.rl
import ui.scene
fun<T> update(T t):
    return
using Handler = Callback<update>
# TEMPLATE: template function update cannot be a template argument
