# RUN: rlc %s -o %t --type-checked 2>&1 | FileCheck %s

# compile time functions tell enums from other classes, and check traits on
# locals declared with a type parameter

enum Dir:
    left
    right

cls Point:
    Int x

fun as_int(Point p) -> Int:
    return p.x

trait<T> Countable:
    fun as_int(T value) -> Int

fun countable(type T) -> Bool:
    let value : T
    return value is Countable

fun is_string(type T) -> Bool:
    let value : T
    return value is StringLiteral

fun main() -> Int:
    # CHECK: remark: true
    static_print(is_enumeration(Dir))
    # CHECK: remark: false
    static_print(is_enumeration(Point))
    # CHECK: remark: false
    static_print(is_enumeration(Int))
    # CHECK: remark: true
    static_print(countable(Dir))
    # CHECK: remark: true
    static_print(countable(Point))
    # CHECK: remark: false
    static_print(countable(Bool))
    # CHECK: remark: true
    static_print(is_string(StringLiteral))
    # CHECK: remark: false
    static_print(is_string(Int))
    return 0
