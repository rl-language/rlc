# The members of a template class are destroyed, also those with a type that nothing
# else in the program destroys.
#
# RUN: rlc %s -o %t%exeext -i %stdlib
# RUN: %t%exeext | FileCheck %s
# CHECK: added
# CHECK-NEXT: dropped a name
# CHECK-NEXT: end

import collections.vector
import serialization.print

cls Name:
    Int value

    fun init():
        self.value = 0

    fun drop():
        if self.value != 0:
            print("dropped a name")

cls<T> Holder:
    T extra
    Vector<Name> names

    fun add():
        self.names.resize(1)
        self.names.get(0).value = 1

fun<T> hold(T extra):
    let holder : Holder<T>
    holder.extra = extra
    holder.add()
    print("added")

fun main() -> Int:
    hold(3)
    print("end")
    return 0
