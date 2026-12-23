# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# RUN: rlc %s --shared -o %t.so -i %stdlib
# RUN: rlc %s --python -o %t.py -i %stdlib

# A template parameter whose type is an alias of an alternative.
enum Named:
    red
    green

cls Rgb:
    Int r

using Color = Named | Rgb

fun value_of(Color color) -> Int:
    if color is Rgb:
        return color.r
    return 1

cls<Color C> Paint:
    Bool unused

trait<T> Shown:
    fun show(T t, Color color) -> Int

fun show(Bool t, Color color) -> Int:
    return value_of(color)

fun<Color C> direct(Paint<C> paint) -> Int:
    return value_of(C)

fun<Shown T, Color C> through(T t, Paint<C> paint) -> Int:
    return show(t, C)

fun main() -> Int:
    let paint : Paint<Rgb{r: 4}>
    let other : Paint<Named::green>
    return direct(paint) + through(true, paint) + direct(other) - 9
