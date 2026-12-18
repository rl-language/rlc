# RUN: rlc %s -o %t -i %stdlib 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s --format -i %stdlib 2>/dev/null > %t.rl
# RUN: rlc %t.rl --format -i %stdlib 2>/dev/null | diff %t.rl -
# RUN: FileCheck %s --check-prefix=FORMAT --input-file %t.rl

import collections.vector

using Number = Int

fun storage(type T) -> type:
    # FORMAT: static_print(type T)
    static_print(type T)
    # FORMAT: static_print(T is Int)
    static_print(T is Int)
    if T is Int:
        return Float
    return Vector<T>

fun main() -> Int:
    # CHECK: static_print.rl:13:5: remark: Bool
    # CHECK: static_print.rl:15:5: remark: false
    # CHECK: static_print.rl:[[# @LINE + 2]]:5: remark: Vector<Bool>
    # FORMAT: static_print(type storage(Bool))
    static_print(type storage(Bool))
    # CHECK: static_print.rl:13:5: remark: Int
    # CHECK: static_print.rl:15:5: remark: true
    # CHECK: static_print.rl:[[# @LINE + 2]]:5: remark: Float
    # FORMAT: static_print(type storage(Number))
    static_print(type storage(Number))
    # CHECK: static_print.rl:[[# @LINE + 1]]:5: remark: Int
    static_print(type Number)
    # CHECK: static_print.rl:[[# @LINE + 1]]:5: remark: 3
    static_print(3)
    # CHECK: static_print.rl:[[# @LINE + 2]]:5: remark: true
    # FORMAT: static_print(true and !false)
    static_print(true and !false)
    let x = 4
    # CHECK: static_print.rl:[[# @LINE + 1]]:5: remark: true
    static_print(x is Int)
    # CHECK: static_print.rl:[[# @LINE + 2]]:5: remark: 2.5
    # FORMAT: static_print(2.5) # a float
    static_print(2.5) # a float
    return 0
