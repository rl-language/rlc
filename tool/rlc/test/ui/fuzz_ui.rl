# RUN: split-file %s %t
# RUN: rlc %t/no_button.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui -o %t/no_button%exeext
# RUN: not %t/no_button%exeext -runs=100 -seed=1 -artifact_prefix=%t/ 2>&1 | FileCheck %s --check-prefix=BUTTON
# RUN: rlc %t/changes.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui -o %t/changes%exeext
# RUN: not %t/changes%exeext -runs=100 -seed=1 -artifact_prefix=%t/ 2>&1 | FileCheck %s --check-prefix=CHANGES
# RUN: rlc %t/no_button.rl -i %stdlib --interpret=show 2>/dev/null | FileCheck %s --check-prefix=SHOW
# UNSUPPORTED: interpret

# Mistakes in interfaces that the fuzz mode ui finds.

# BUTTON: # nothing to click for GameStop
# CHANGES: # a function of the interface changes the game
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
