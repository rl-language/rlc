# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --interpret

cls<Source, T...> Widget:
    Bool show
    T items...
    Int spacing

fun<S, T...> configure(Widget<S, T...> widget):
    widget.spacing = 12

fun main() -> Int:
    let empty : Widget<Int>
    let full : Widget<Bool,Int,Bool,Float>
    configure(empty)
    configure(full)
    if full.spacing != 12 or empty.spacing != 12:
        return 1
    return 0
