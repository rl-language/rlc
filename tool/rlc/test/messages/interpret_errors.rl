# RUN: split-file %s %t
# RUN: not rlc --interpret %t/bounds.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=BOUNDS
# RUN: not rlc --interpret %t/freed.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=FREED
# RUN: not rlc --interpret %t/uninitialized.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=UNINITIALIZED
# RUN: not rlc --interpret %t/division.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=DIVISION
# RUN: not rlc --interpret %t/recursion.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=RECURSION
# RUN: not rlc --interpret %t/assert.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=ASSERT
# RUN: not rlc --interpret %t/array.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=ARRAY
# RUN: not rlc --interpret %t/exit.rl -i %stdlib

# BOUNDS: bounds.rl:3:6: error: index 3 is out of bounds of a memory block of 2 elements
# FREED: freed.rl:4:6: error: memory accessed after it was freed
# UNINITIALIZED: uninitialized.rl:3:17: error: this value is used before it is initialized
# DIVISION: division.rl:2:14: error: division by zero
# RECURSION: recursion.rl:2:12: error: exceeded the maximum depth of 20000 nested calls
# ASSERT: assert.rl:2:5 error: the value is negative
# ARRAY: array.rl:4:18 error: Out of bounds array access.

#--- bounds.rl
fun main() -> Int:
    let p = __builtin_malloc_do_not_use<Int>(2)
    p[3] = 1
    return 0

#--- freed.rl
fun main() -> Int:
    let p = __builtin_malloc_do_not_use<Int>(2)
    __builtin_free_do_not_use(p)
    p[0] = 1
    return 0

#--- uninitialized.rl
fun main() -> Int:
    let p = __builtin_malloc_do_not_use<Int>(2)
    return p[0] + 1

#--- division.rl
fun divide(Int x, Int y) -> Int:
    return x / y

fun main() -> Int:
    return divide(4, 0)

#--- recursion.rl
fun forever(Int x) -> Int:
    return forever(x + 1)

fun main() -> Int:
    return forever(0)

#--- assert.rl
fun check(Int x):
    assert(x >= 0, "the value is negative")

fun main() -> Int:
    check(-1)
    return 0

#--- array.rl
fun main() -> Int:
    let values : Int[3]
    let index = 3
    return values[index]

#--- exit.rl
fun main() -> Int:
    return 3
