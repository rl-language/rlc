# RUN: rlc %s -i %stdlib -o %t 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --interpret 2>&1 | FileCheck %s
# RUN: rlc %s -i %stdlib --format > %t.rl
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -

cls<T...> Tuple:
    T items...

cls Empty:
    pass

using Choice = Int | Bool

map view:
    for<T> T -> Tuple<view(field_types(T))...>
    for<T...> Tuple<T...> -> Tuple<view(T)...>
    Int, Bool -> Float

map options:
    for<T> T -> Tuple<view(alternative_types(T))...>

fun main() -> Int:
    # CHECK: remark: Tuple<Float, Float>
    static_print(options(Choice))
    # CHECK: remark: Tuple<Float, Float>
    static_print(type view(Tuple<Bool, Int>))
    # CHECK: remark: Tuple
    static_print(view(Empty))
    return 0
