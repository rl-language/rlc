# RUN: rlc %s -i %stdlib -o %t --type-checked 2>&1 | FileCheck %s
# RUN: rlc %s -i %stdlib --format > %t.rl
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -

import action

cls<A, Args...> Handler:
    Args args...

map handler:
    Int -> Handler<GameMark, Int>
    for<T> T -> Bool

@classes
act play() -> Game:
    act mark(Int x)

fun main() -> Int:
    # CHECK: remark: Handler<GameMark, Int>
    static_print(type handler(Int))
    # CHECK: remark: ["x"]
    static_print(field_names(GameMark))
    return 0
