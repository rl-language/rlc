# RUN: rlc %s -o %t -i %stdlib --type-checked 2>&1 | FileCheck %s

# an Int constant can be the argument of an Int template parameter, without
# errors, and keeps its value in the type

import bounded_arg

const ROWS = 11

# CHECK-NOT: error
using Row = BInt<0, ROWS>

fun main() -> Int:
    # CHECK: remark: BInt<0, 11>
    static_print(type Row)
    let r : Row
    return 0
