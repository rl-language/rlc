# RUN: rlc %s -i %stdlib -o %t 2>&1 | FileCheck %s
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --format > %t.rl
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -

# Both rules return the same interned type.
map choose:
    Int -> Bool
    for<T> T -> Bool

fun<T> selected(T value) -> StringLiteral:
    return source_location(choose(T))

fun main() -> Int:
    # CHECK: source_location.rl:8:12
    static_print(source_location(choose(Int)))
    # CHECK: source_location.rl:9:17
    static_print(source_location(choose(Float)))
    let specific = source_location(choose(Int))
    let fallback = selected(0.0)
    return 0
