# RUN: split-file %s %t
# RUN: rlc-lsp --annotated %t/names.rl -i %stdlib | FileCheck %t/names.rl
# RUN: rlc-lsp --annotated %t/completion.rl -i %stdlib | FileCheck %t/completion.rl
# RUN: rlc-lsp --annotated %t/unused.rl -i %stdlib | FileCheck %t/unused.rl

# Template action functions, and the lines that declare their copies.

#--- names.rl
cls<T> Box:
    T content

act pick() -> Pick:
    act choose(Int card)
    frm chosen = card

act<T> round(frm T phase) -> Round:
    frm turn = 0
    subaction phase
    act skip(frm Int why)
    turn = why

# CHECK: diagnostics
# CHECK-NOT: error
act pick_round -> PickRound = round<Pick>
#     ^ definition
# CHECK-NEXT: definition
# CHECK-NEXT: `act pick_round -> PickRound = round<Pick>`
#                     ^ definition
# CHECK-NEXT: definition
# CHECK-NEXT: `act pick_round -> PickRound = round<Pick>`
#                     ^ hover
# CHECK-NEXT: hover
# CHECK-NEXT: act pick_round -> PickRound = round<Pick>
#                              ^ definition
# CHECK-NEXT: definition
# CHECK-NEXT: `act<T> round(frm T phase) -> Round:`
#                              ^ references
# CHECK-NEXT: references
# CHECK-NEXT: [[@LINE-15]]:31 `round`
# CHECK-NEXT: [[@LINE+8]]:29 `round`
# CHECK-NEXT: [[@LINE+18]]:13 `let r = round<T>(phase)`
#                              ^ hover
# CHECK-NEXT: hover
# CHECK-NEXT: round: (frm T) -> Round<T>
#                                   ^ hover
# CHECK-NEXT: hover
# CHECK-NEXT: cls Pick
act int_round -> IntRound = round<Int>
using Mine = Box<PickRound>
#                  ^ definition
# CHECK-NEXT: definition
# CHECK-NEXT: `act pick_round -> PickRound = round<Pick>`
using Same = Box<Round<Int>>
#                  ^ definition
# CHECK-NEXT: definition
# CHECK-NEXT: `act<T> round(frm T phase) -> Round:`

fun<T> start(T phase) -> Round<T>:
    let r = round<T>(phase)
    #         ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `act<T> round(frm T phase) -> Round:`
    r.skip(1)
    #   ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `act skip(frm Int why)`
    return r

fun main() -> Int:
    let r = pick_round(pick())
    #         ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `act pick_round -> PickRound = round<Pick>`
    #         ^ hover
    # CHECK-NEXT: hover
    # CHECK-NEXT: pick_round: (frm Pick) -> PickRound
    r.choose(1)
    r.skip(r.turn)
    #          ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `frm turn = 0`
    let e = round<Pick>(pick())
    #         ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: `act pick_round -> PickRound = round<Pick>`
    return 0

#--- completion.rl
act<T> round(frm T phase) -> Round:
    act skip(frm Int why)
    frm turn = why

fun<T> f(Round<T> x):
    x.
    # ^ completion
    # CHECK: completion
    # CHECK-NEXT: resume_index Int
    # CHECK-NEXT: phase T
    # CHECK-NEXT: why Int
    # CHECK-NEXT: turn Int
    # CHECK-NEXT: is_done (Round<T> frame)  -> Bool
    # CHECK-NEXT: skip (Round<T> frame, Int why)
    return

#--- unused.rl
act<T> round(frm T phase) -> Round:
    act skip(frm Int why)
    phase.play()
    # CHECK: `phase.play()` error: Could not find matching function play(T)
