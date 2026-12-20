# RUN: rlc %s -i %stdlib -o %t 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --interpret 2>&1 | FileCheck %s
# RUN: rlc %s -i %stdlib --format > %t.rl
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -

cls<T> Box:
    T value

cls<T...> Tuple:
    T elements...

fun map_ui(type T) -> type:
    return Float

fun<T> map_ui(type<Box<T>> V) -> type:
    return Box<map_ui(T)>

fun map_ui(type<Box<Bool>> T) -> type:
    return Int

fun<T...> map_ui(type<Tuple<T...>> V) -> type:
    return Tuple<map_ui(T)...>

# CHECK: remark: Int
# CHECK: remark: Box<Float>
# CHECK: remark: Tuple<Int, Box<Float>>
fun main() -> Int:
    static_print(type map_ui(Box<Bool>))
    static_print(type map_ui(Box<Int>))
    static_print(type map_ui(Tuple<Box<Bool>, Box<Int>>))
    return 0
