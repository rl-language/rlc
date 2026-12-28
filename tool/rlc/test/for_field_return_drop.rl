# A return inside of a loop over fields destroys the variables around the loop.
#
# RUN: rlc %s -o %t%exeext -i %stdlib
# RUN: %t%exeext | FileCheck %s
# CHECK: at the first field
# CHECK-NEXT: destroyed 1
# CHECK-NEXT: at the second field
# CHECK-NEXT: destroyed 1
# CHECK-NEXT: after the loop
# CHECK-NEXT: destroyed 1
# CHECK-NEXT: without a template
# CHECK-NEXT: destroyed 2
# CHECK-NEXT: a variable of the loop
# CHECK-NEXT: destroyed 3
# CHECK-NEXT: destroyed 4
# CHECK-NEXT: destroyed 3
# CHECK-NEXT: end

import serialization.print
import string

cls Loud:
    Int value

    fun init():
        self.value = 0

    fun drop():
        if self.value != 0:
            print("destroyed "s + to_string(self.value))

cls Two:
    Int a
    Int b

fun<T> is_number(T field, Int number) -> Bool:
    if field is Int:
        return field == number
    return false

fun<T> outside(T fields, Int number) -> Int:
    let loud : Loud
    loud.value = 1
    for field of fields:
        if is_number(field, number):
            return 1
    return 0

fun direct(Two fields, Int number) -> Int:
    let loud : Loud
    loud.value = 2
    for field of fields:
        if is_number(field, number):
            return 1
    return 0

fun<T> inside(T fields, Int number) -> Int:
    let before : Loud
    before.value = 4
    for field of fields:
        let loud : Loud
        loud.value = 3
        if is_number(field, number):
            return 1
    return 0

fun main() -> Int:
    let fields : Two
    fields.b = 1
    print("at the first field")
    outside(fields, 0)
    print("at the second field")
    outside(fields, 1)
    print("after the loop")
    outside(fields, 2)
    print("without a template")
    direct(fields, 1)
    print("a variable of the loop")
    inside(fields, 1)
    print("end")
    return 0
