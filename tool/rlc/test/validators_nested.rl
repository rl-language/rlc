# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s
# RUN: rlc %s -i %stdlib --interpret | FileCheck %s

# Validators of several types, templates, that own memory and without fields,
# in frames that wait together and for the same name at different times.

import action
import string
import collections.vector

cls Many:
    Vector<Int> ok

cls Reach:
    Int max

cls Even:
    fun x():
        return

fun<Frame> is_valid(Many m, Frame frame, Int x) -> Bool:
    let i = 0
    while i != m.ok.size():
        if m.ok.get(i) == x:
            return true
        i = i + 1
    return false

fun<Frame> is_valid(Reach r, Frame frame, Int x) -> Bool:
    return x <= r.max

fun<Frame> is_valid(Even e, Frame frame, Int x) -> Bool:
    return x % 2 == 0

fun even() -> Even:
    let e : Even
    return e

fun reach(Int m) -> Reach:
    let r : Reach
    r.max = m
    return r

fun many(Int a, Int b) -> Many:
    let r : Many
    r.ok.append(a)
    r.ok.append(b)
    return r

act walk(frm Int m) -> Walk:
    act move_to(frm Int x) {m > 0, reach(m), x != 1, even()}
    actions:
        act move_to(frm Int x2) {many(x, m)}
        act rest()

act fly(frm Int m) -> Fly:
    act move_to(Int x) {many(m, 2)}
    act land()

act plain() -> Plain:
    act move_to(Int x) {x == 9}

act both() -> Both:
    subaction* w = walk(4)
    subaction* f = fly(8)
    subaction* p = plain()
    act move_to(Int x) {reach(3)}

@classes
act play() -> Game:
    subaction* b = both()
    act move_to(Int x) {x == 3}
    actions:
        act go(Bool z) {z}
        act stop()
    frm w = walk(4)
    frm f = fly(8)
    subaction* w, f

fun<T> show(T v):
    if v is Bool:
        print("not built"s)
    if v is Reach:
        print("reach "s + to_string(v.max))
    if v is Many:
        print("many "s + to_string(v.ok.size()))
    if v is Even:
        print("even"s)

fun<T> show_all(T value):
    if value is Alternative:
        for kind of value:
            using Kind = type(kind)
            if value is Kind:
                show_all(value)
    else if value is WalkMoveToValidators:
        print("walk"s)
        let first = value.first
        show(first)
        let second = value.second
        show(second)
    else if value is FlyMoveToValidators:
        print("fly"s)
        let first = value.first
        show(first)
    else if value is BothMoveToValidators:
        print("both"s)
        let first = value.first
        show(first)
    else if value is GameNoValidators:
        print("none"s)
    else:
        print("other"s)

fun step(Game g, Int x):
    let a : GameMoveTo
    a.x = x
    let any : AnyGameAction
    any = a
    print("--- "s + to_string(x) + " "s + to_string(can apply(a, g)))
    show_all(validators_of(a, g))
    show_all(validators_of(any, g))
    if can apply(a, g):
        apply(a, g)

fun main() -> Int:
    let g = play()
    step(g, 1)
    step(g, 5)
    step(g, 2)
    step(g, 3)
    step(g, 4)
    step(g, 2)
    step(g, 3)
    g.land()
    step(g, 8)
    step(g, 9)
    step(g, 4)
    step(g, 2)
    step(g, 3)
    let any : AnyGameAction
    let go : GameGo
    go.z = true
    any = go
    show_all(validators_of(any, g))
    apply(any, g)
    step(g, 2)
    step(g, 4)
    print("only the second child waits"s)
    let a : GameMoveTo
    show_all(validators_of(a, g))
    return 0

# CHECK: --- 1 false
# CHECK-NEXT: walk
# CHECK-NEXT: reach 4
# CHECK-NEXT: even
# CHECK-NEXT: walk
# CHECK-NEXT: reach 4
# CHECK-NEXT: even
# CHECK-NEXT: --- 5 false
# CHECK-NEXT: walk
# CHECK-NEXT: reach 4
# CHECK-NEXT: even
# CHECK-NEXT: walk
# CHECK-NEXT: reach 4
# CHECK-NEXT: even
# CHECK-NEXT: --- 2 true
# CHECK-NEXT: walk
# CHECK-NEXT: reach 4
# CHECK-NEXT: even
# CHECK-NEXT: walk
# CHECK-NEXT: reach 4
# CHECK-NEXT: even
# CHECK-NEXT: --- 3 false
# CHECK-NEXT: walk
# CHECK-NEXT: many 2
# CHECK-NEXT: not built
# CHECK-NEXT: walk
# CHECK-NEXT: many 2
# CHECK-NEXT: not built
# CHECK-NEXT: --- 4 true
# CHECK-NEXT: walk
# CHECK-NEXT: many 2
# CHECK-NEXT: not built
# CHECK-NEXT: walk
# CHECK-NEXT: many 2
# CHECK-NEXT: not built
# CHECK-NEXT: --- 2 true
# CHECK-NEXT: fly
# CHECK-NEXT: many 2
# CHECK-NEXT: fly
# CHECK-NEXT: many 2
# CHECK-NEXT: --- 3 false
# CHECK-NEXT: fly
# CHECK-NEXT: not built
# CHECK-NEXT: none
# CHECK-NEXT: --- 8 false
# CHECK-NEXT: both
# CHECK-NEXT: not built
# CHECK-NEXT: both
# CHECK-NEXT: not built
# CHECK-NEXT: --- 9 true
# CHECK-NEXT: both
# CHECK-NEXT: not built
# CHECK-NEXT: both
# CHECK-NEXT: not built
# CHECK-NEXT: --- 4 false
# CHECK-NEXT: both
# CHECK-NEXT: reach 3
# CHECK-NEXT: both
# CHECK-NEXT: reach 3
# CHECK-NEXT: --- 2 true
# CHECK-NEXT: both
# CHECK-NEXT: reach 3
# CHECK-NEXT: both
# CHECK-NEXT: reach 3
# CHECK-NEXT: --- 3 true
# CHECK-NEXT: both
# CHECK-NEXT: not built
# CHECK-NEXT: both
# CHECK-NEXT: not built
# CHECK-NEXT: none
# CHECK-NEXT: --- 2 true
# CHECK-NEXT: walk
# CHECK-NEXT: reach 4
# CHECK-NEXT: even
# CHECK-NEXT: walk
# CHECK-NEXT: reach 4
# CHECK-NEXT: even
# CHECK-NEXT: --- 4 true
# CHECK-NEXT: walk
# CHECK-NEXT: many 2
# CHECK-NEXT: not built
# CHECK-NEXT: walk
# CHECK-NEXT: many 2
# CHECK-NEXT: not built
# CHECK-NEXT: only the second child waits
# CHECK-NEXT: fly
# CHECK-NEXT: many 2
