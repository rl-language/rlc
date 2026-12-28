# A game whose action is not called play works everywhere with --action, also when
# there is another game in the same file.
#
# RUN: rlc %s -i %stdlib --action=duel --interpret=show | FileCheck %s --check-prefix=SHOW
# RUN: printf 'click 0\nclick 2\nquit\n' > %t.in
# RUN: rlc %s -i %stdlib --action=duel --interpret=play_ui < %t.in | FileCheck %s --check-prefix=PLAY
# RUN: rlc %s -i %stdlib --action=duel --interpret=fuzz | FileCheck %s --check-prefix=FUZZ
# RUN: rlc %s -i %stdlib --action=duel --interpret=fuzz --fuzz-mode=bytes | FileCheck %s --check-prefix=FUZZ
# RUN: rlc %s -i %stdlib --action=duel --interpret=fuzz --fuzz-mode=ui | FileCheck %s --check-prefix=CLICKS
# RUN: rlc %s -i %stdlib --action=duel --interpret=fuzz --fuzz-mode=ui --fuzz-print=actions > %t.actions
# RUN: FileCheck %s --check-prefix=FUZZ < %t.actions
# RUN: not grep click %t.actions
# RUN: rlc %s -i %stdlib --action=duel --interpret=fuzz --fuzz-mode=ui --fuzz-print=nothing | FileCheck %s --check-prefix=NOTHING
# RUN: rlc %s -i %stdlib --action=duel --interpret=canvas | FileCheck %s --check-prefix=CANVAS
# UNSUPPORTED: interpret

# SHOW: count: Label "8"
# SHOW: target 0: DuelTake {n: 1}
# PLAY: target 0: DuelTake
# PLAY: "7"
# PLAY: "4"
# FUZZ: take {n:
# CLICKS: click
# CLICKS: 0 problems
# NOTHING: {{^}}# 100 steps, 0 problems
# CANVAS: export const build

import action
import observation
import ui.scene

@classes
act duel() -> Duel:
    frm count : BInt<0, 9>
    count = 8
    frm turn = 0
    while count.value > 0:
        act take(BInt<1, 4> n) { n.value <= count.value }
        count = count.value - n.value
        turn = 1 - turn

@classes
act play() -> Game:
    act wait()

fun get_num_players() -> Int:
    return 2

fun get_current_player(Duel game) -> Int:
    if game.is_done():
        return -4
    return game.turn

fun score(Duel game, Int player) -> Float:
    if !game.is_done():
        return 0.0
    if game.turn == player:
        return -1.0
    return 1.0

fun choose(Duel game, Int player, Int random) -> AnyDuelAction:
    let one : BInt<1, 4>
    one = 1
    let taken : DuelTake
    taken.n = one
    let result : AnyDuelAction
    result = taken
    return result

map to_scene:
    Duel -> Column<Field<Duel.count>, ActionButtons<DuelTake>>
    Duel.count -> Label<Text{}>
