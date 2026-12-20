# RUN: split-file %s %t
# RUN: not rlc --interpret %t/bounds.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=BOUNDS
# RUN: not rlc --interpret %t/freed.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=FREED
# RUN: not rlc --interpret %t/uninitialized.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=UNINITIALIZED
# RUN: not rlc --interpret %t/division.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=DIVISION
# RUN: not rlc --interpret %t/recursion.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=RECURSION
# RUN: not rlc --interpret %t/assert.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=ASSERT
# RUN: not rlc --interpret %t/array.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=ARRAY
# RUN: not rlc --interpret %t/exit.rl -i %stdlib
# RUN: not rlc --interpret %t/library.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=LIBRARY
# RUN: not rlc --interpret %t/generated.rl -i %stdlib 2>&1 | FileCheck %s --check-prefix=GENERATED

# BOUNDS: bounds.rl:3:6: error: index 3 is out of bounds of a memory block of 2 elements
# FREED: freed.rl:4:6: error: memory accessed after it was freed
# UNINITIALIZED: uninitialized.rl:3:17: error: this value is used before it is initialized
# errors show the calls that led to them, the innermost first
# DIVISION: division.rl:2:14: error: division by zero
# DIVISION: division.rl:5:12: note: called from main
# RECURSION: recursion.rl:2:12: error: exceeded the maximum depth of 20000 nested calls
# RECURSION-COUNT-10: recursion.rl:2:12: note: called from forever
# RECURSION: note: ... 19979 more calls
# RECURSION-COUNT-9: recursion.rl:2:12: note: called from forever
# RECURSION: recursion.rl:5:12: note: called from main
# ASSERT: assert.rl:2:5 error: the value is negative
# ASSERT: assert.rl:2:5: error: the value is negative
# ASSERT: assert.rl:5:5: note: called from main
# the calls made by the functions the compiler generates are not shown
# GENERATED: generated.rl:3:19: error: division by zero
# GENERATED-NOT: note
# GENERATED: generated.rl:9:17: note: called from main
# GENERATED-NOT: note
# LIBRARY: vector.rl:{{.*}}: error: out of bound vector access
# errors in templates say which instance they are in
# LIBRARY: note: in get(Vector<Int>, Int)
# LIBRARY-NOT: note
# LIBRARY: library.rl:7:20: note: called from read
# LIBRARY-NOT: note
# LIBRARY: library.rl:13:12: note: called from main
# LIBRARY-NOT: note
# ARRAY: array.rl:4:18: error: index 3 is out of bounds of an array of 3 elements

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

#--- library.rl
import collections.vector

cls Holder:
    Vector<Int> values

fun read(Holder h, Int i) -> Int:
    return h.values.get(i)

fun main() -> Int:
    let h : Holder
    h.values.append(1)
    let copy = h
    return read(copy, 4)

#--- generated.rl
cls Inner:
    fun init():
        let x = 1 / 0

cls Outer:
    Inner inner

fun main() -> Int:
    let outer : Outer
    return 0
