# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s
# RUN: rlc %s -i %stdlib --interpret | FileCheck %s
# CHECK-NOT: NO
# CHECK-COUNT-12: yes
# CHECK-NOT: NO

import action
import string

cls Board:
    Int limit

cls Reach:
    Int max

fun is_valid(Reach r, Movement frame, Board board, Int x) -> Bool:
    return x <= r.max and x <= board.limit and x != frame.last

# it has no @classes, and its parent has
act movement(ctx Board board, frm Int m) -> Movement:
    frm last = -1
    act move_to(Int x) {x > 0, reach(m)}
    last = x
    act move_to(Int x) {reach(m + 1)}
    act stop()

fun reach(Int m) -> Reach:
    let r : Reach
    r.max = m
    return r

@classes
act play() -> Game:
    frm board : Board
    board.limit = 7
    subaction*(board) mv = movement(board, 5)

fun check(Bool b):
    if b:
        print("yes"s)
    else:
        print("NO"s)

# goes through the groups, whose names cannot be written
fun<T> holds_reach(T value) -> Bool:
    if value is MovementMoveToValidators:
        let first = value.first
        return first is Reach
    if value is Alternative:
        for kind of value:
            using Kind = type(kind)
            if value is Kind:
                return holds_reach(value)
    return false

fun main() -> Int:
    let g = play()
    let a : GameMoveTo
    a.x = 6
    check(!can apply(a, g))
    # what the child would answer, with what the parent has fixed
    let v = validators_of(a, g)
    check(v.first is Reach)
    let first = v.first
    if first is Reach:
        check(first.max == 5)
    # a condition before the validator is false
    a.x = 0
    v = validators_of(a, g)
    check(v.first is Bool)
    a.x = 4
    check(can apply(a, g))
    apply(a, g)
    check(!can g.move_to(4))
    check(can g.move_to(6))
    check(!can g.move_to(8))
    v = validators_of(a, g)
    first = v.first
    if first is Reach:
        check(first.max == 6)
    let any : AnyGameAction
    any = a
    let all = validators_of(any, g)
    check(holds_reach(all))
    any.assign(a)
    g.move_to(6)
    check(!holds_reach(validators_of(any, g)))
    let stop : GameStop
    check(validators_of(stop, g) is GameNoValidators)
    return 0
