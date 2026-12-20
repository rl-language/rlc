# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext

# the functions the compiler declares for enums can be called as methods too,
# also in templates and on values of value template parameters
enum Palette:
    none
    red
    blue

cls<Palette P> Tint:
    Bool unused

fun<Palette P> index(Tint<P> t) -> Int:
    return P.as_int()

fun<T> twice(T t) -> Int:
    let p = Palette::blue
    return p.as_int() * 2

fun main() -> Int:
    let p = Palette::red
    let t : Tint<blue>
    if p.as_int() != 1 or as_int(p) != 1:
        return 1
    if p.max() != 2:
        return 2
    if index(t) != 2:
        return 3
    if twice(0) != 4:
        return 4
    return 0
