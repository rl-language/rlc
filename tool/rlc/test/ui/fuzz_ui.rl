# RUN: split-file %s %t
# RUN: not rlc %t/no_button.rl %stdlib/ui/screen_entry.rl -i %stdlib --interpret=fuzz_ui 2>/dev/null | FileCheck %s --check-prefix=BUTTON
# RUN: not rlc %t/changes.rl %stdlib/ui/screen_entry.rl -i %stdlib --interpret=fuzz_ui 2>/dev/null | FileCheck %s --check-prefix=CHANGES
# RUN: rlc %t/never.rl %stdlib/ui/screen_entry.rl -i %stdlib --interpret=fuzz_ui 2>/dev/null | FileCheck %s --check-prefix=NEVER
# RUN: rlc %t/no_button.rl %stdlib/ui/screen_entry.rl -i %stdlib --interpret=show_ui 2>/dev/null | FileCheck %s --check-prefix=SHOW
# UNSUPPORTED: interpret

# Mistakes in interfaces that fuzz_ui finds.

# BUTTON: # nothing to click for GameStop
# BUTTON: 1 problems
# CHANGES: # a function of the interface changes the game
# CHANGES: 1 problems
# NEVER: # never legal in this run: GameStop of never.rl:
# NEVER: 0 problems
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

#--- never.rl
import ui.scene
@classes
act play() -> Game:
    frm count = 0
    while count < 5:
        actions:
            act add()
                count = count + 1
            act stop() { count == 7 }
                count = 5
map to_scene:
    Game -> Column<Field<Game.count>, ActionButtons<GameAdd, GameStop>>
