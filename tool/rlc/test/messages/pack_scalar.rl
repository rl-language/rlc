# RUN: rlc %s -o %t -i %stdlib --expect-fail --print-ir-on-failure=false 2>&1 | FileCheck %s

cls<T...> Tuple:
    T items...

# CHECK: a type pack cannot be used as a single type
fun<T...> first(Tuple<T...> value) -> T:
    let result : T
    return result
