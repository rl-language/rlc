# RUN: split-file %s %t
# RUN: rlc-lsp --annotated %t/parameter.rl -i %stdlib | FileCheck %t/parameter.rl
# RUN: rlc-lsp --annotated %t/argument.rl -i %stdlib | FileCheck %t/argument.rl
# RUN: rlc-lsp --annotated %t/body.rl -i %stdlib | FileCheck %t/body.rl
# RUN: rlc-lsp --annotated %t/actions.rl -i %stdlib | FileCheck %t/actions.rl
# RUN: rlc-lsp --annotated %t/copy.rl -i %stdlib | FileCheck %t/copy.rl
# RUN: rlc-lsp --annotated %t/copy_name.rl -i %stdlib | FileCheck %t/copy_name.rl
# RUN: rlc-lsp --annotated %t/moves.rl -i %stdlib | FileCheck %t/moves.rl
# RUN: rlc-lsp --annotated %t/can.rl -i %stdlib | FileCheck %t/can.rl
# RUN: rlc-lsp --annotated %t/after_return.rl -i %stdlib | FileCheck %t/after_return.rl
# RUN: rlc-lsp --annotated %t/subaction.rl -i %stdlib | FileCheck %t/subaction.rl
# RUN: rlc-lsp --annotated %t/compile_time.rl -i %stdlib | FileCheck %t/compile_time.rl
# RUN: rlc-lsp --annotated %t/enum_value.rl -i %stdlib | FileCheck %t/enum_value.rl --implicit-check-not=terminator

# Files as they are while someone types them.

#--- parameter.rl
trait<T> Deck:
    fun draw(T deck) -> Int

act<Deck T>
# CHECK: error: Unexpected token
# CHECK-NOT: terminator

#--- argument.rl
cls Ring:
    Int current

act<T> draft(ctx T deck, frm Ri
#                             ^ completion
# CHECK-NOT: terminator
# CHECK: completion
# CHECK: Ring

#--- body.rl
trait<T> Deck:
    fun draw(T deck) -> Int

act<Deck T> draft(ctx T deck) -> Draft:
    act pick(Int card)
    deck.
#        ^ completion
# CHECK: completion
# CHECK-NEXT: draw

#--- actions.rl
act draft(frm Int card) -> Draft:
    actions:
# CHECK: diagnostics
# CHECK: error

#--- copy.rl
act<T> draft(frm T deck) -> Draft:
    act pick(Int card)

act int_draft -> IntDraft = 
#                           ^ completion
# CHECK: completion
# CHECK-NEXT: draft
# CHECK-NOT: Int

#--- copy_name.rl
act<T> draft(frm T deck) -> Draft:
    act pick(Int card)

act int_draft -> IntDraft = dr
#                             ^ completion
# CHECK: completion
# CHECK-NEXT: draft
# CHECK-NOT: Int

#--- moves.rl
act<T> draft(frm T deck) -> Draft:
    act pick(Int card)

act int_draft -> IntDraft = draft<Int>

fun main() -> Int:
    let s = int_draft(1)
    s.
#     ^ completion
# CHECK: completion
# CHECK-NEXT: resume_index Int
# CHECK-NEXT: deck Int
# CHECK-NEXT: pick (Int card)
# CHECK-NEXT: is_done
# CHECK-NOT: pick
    return 0

#--- can.rl
cls Ring:
    Int current

fun full(Ring ring) -> Bool:
    return true

fun main() -> Int:
    let r : Ring
    if can full(r.
#                 ^ completion
# CHECK: completion
# CHECK-NEXT: current Int

#--- after_return.rl
cls Ring:
    Int current

fun main() -> Int:
    let r : Ring
    if r.current == 1:
        return 1
        let x = r.
#                 ^ completion
# CHECK-NOT: last operation
# CHECK: completion
# CHECK-NEXT: current Int

#--- subaction.rl
cls Ring:
    Int current

act draft(frm Ring ring) -> Draft:
    act pick(Int card)
    subaction (ring.
#                   ^ completion
# CHECK: completion
# CHECK-NEXT: current Int

#--- enum_value.rl
enum Color:
    red:
        Int number = 1
    blue:
        Int number .

fun main() -> Int:
    return Color::red.value
    #             ^ hover
    # CHECK: Unexpected token: 'Dot', expected 'Equal'

#--- compile_time.rl
# CHECK: Unexpected token: 'Newline', expected 'Colons'
cls<Int N> Circle:
    Bool unused

fun main() -> Int:
    let circle : Circle<3>
    circle.unused = true
    #       ^ completion
    # CHECK: unused
    return 0

fun kind_of(type<Int> T)
    return 0
