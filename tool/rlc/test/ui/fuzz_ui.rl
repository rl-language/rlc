# RUN: split-file %s %t
# RUN: rlc %t/no_button.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui -o %t/no_button%exeext
# RUN: not %t/no_button%exeext -runs=100 -seed=1 -artifact_prefix=%t/ 2>&1 | FileCheck %s --check-prefix=BUTTON
# RUN: rlc %t/changes.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui -o %t/changes%exeext
# RUN: not %t/changes%exeext -runs=100 -seed=1 -artifact_prefix=%t/ 2>&1 | FileCheck %s --check-prefix=CHANGES
# RUN: rlc %t/no_button.rl -i %stdlib --interpret=show 2>/dev/null | FileCheck %s --check-prefix=SHOW
# RUN: rlc %t/covered.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui --fuzz-print=tree -o %t/covered%exeext
# RUN: not %t/covered%exeext -runs=100 -seed=1 -artifact_prefix=%t/ 2>&1 | FileCheck %s --check-prefix=COVERED
# RUN: rlc %t/last_screen.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui -o %t/last_screen%exeext
# RUN: printf abcdefgh > %t/bytes
# RUN: not %t/last_screen%exeext %t/bytes 2>&1 | FileCheck %s --check-prefix=LAST
# RUN: rlc %t/left_out.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui -o %t/left_out%exeext
# RUN: %t/left_out%exeext -runs=100 -seed=1 -artifact_prefix=%t/ 2>&1 | FileCheck %s --check-prefix=LEFT
# UNSUPPORTED: interpret

# Mistakes in interfaces that the fuzz mode ui finds.

# BUTTON: # nothing to click for GameStop
# CHANGES: # a function of the interface changes the game
# COVERED: Layers
# COVERED: target 0: GameAdd {}
# COVERED: target 1: GameEnd {}
# COVERED: # nothing to click for GameAdd
# LEFT-NOT: nothing to click
# LEFT: Done 100 runs
# LAST: there is nothing to show at the end
# SHOW: legal, but nothing to click:
# SHOW-NEXT: move 1: GameStop

#--- no_button.rl
import ui.scene
@classes
act play() -> Game:
    frm count = 0
    frm stopped = false
    while count < 5 and !stopped:
        actions:
            act add()
                count = count + 1
            act stop()
                stopped = true
map to_scene:
    Game -> Column<Field<Game.count>, ActionButtons<GameAdd>>

# the interface says that stop has no button on purpose
#--- left_out.rl
import ui.scene
@classes
act play() -> Game:
    frm count = 0
    frm stopped = false
    while count < 5 and !stopped:
        actions:
            act add()
                count = count + 1
            act stop()
                stopped = true
fun needs_no_click(AnyGameAction action) -> Bool:
    return action is GameStop
map to_scene:
    Game -> Column<Field<Game.count>, ActionButtons<GameAdd>>

#--- changes.rl
import ui.scene
@classes
act play() -> Game:
    frm count = 0
    while count < 500:
        act add()
        count = count + 1
fun next(Game game) -> Int:
    game.count = game.count + 1
    return game.count
map to_scene:
    Game -> Column<Computed<next, Label<Text{}>>, ActionButtons<GameAdd>>

# one button is on top of the other
#--- covered.rl
import ui.scene
@classes
act play() -> Game:
    frm stopped = false
    while !stopped:
        actions:
            act add()
            act end()
                stopped = true
map to_scene:
    Game -> Layers<ActionButtons<GameAdd>, ActionButtons<GameEnd>>

# the mistake is in the screen after the last action
#--- last_screen.rl
import ui.scene
@classes
act play() -> Game:
    frm count = 0
    while count < 2:
        act add()
        count = count + 1
fun left(Game game) -> Int:
    assert(game.count < 2, "there is nothing to show at the end")
    return 2 - game.count
map to_scene:
    Game -> Column<Computed<left, Label<Text{}>>, ActionButtons<GameAdd>>
