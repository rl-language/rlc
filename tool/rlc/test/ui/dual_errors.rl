# RUN: split-file %s %t
# RUN: not rlc %t/ambiguous.rl %stdlib/ui/pygame_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=AMB
# RUN: not rlc %t/ambiguous.rl -i %stdlib -i %S --interpret=inspect_ui -o %t.out 2>&1 | FileCheck %s --check-prefix=AMB
# RUN: not rlc %t/missing.rl -i %stdlib -i %S --interpret=inspect_ui -o %t.out 2>&1 | FileCheck %s --check-prefix=NONE
# RUN: not rlc %t/conflict.rl %stdlib/ui/pygame_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=DUP
# RUN: not rlc %t/inline.rl -i %stdlib -i %S --interpret=inspect_ui -o %t.out 2>&1 | FileCheck %s --check-prefix=DUP
# RUN: rlc %t/first.rl -i %stdlib -i %S --interpret=inspect_ui -o %t.out
# UNSUPPORTED: interpret
# AMB: base.rl:9:13: error: ambiguous clickable target for simulation events on Game: Button<"a"> and Button<"b">
# AMB-NEXT: Game -> OnClick<GameFinish>
# NONE: base.rl:9:13: error: no clickable target for simulation events on Game
# DUP: base.rl:9:13: error: duplicate event for the same mouse button

#--- base.rl
import scene_targets
import action

@classes
act play() -> Game:
    act finish()

map simulation_events:
    Game -> OnClick<GameFinish>

fun inspect_ui() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 1, "expected just the first target")
    return 0

#--- ambiguous.rl
import base
map to_scene:
    Game -> Row<Button<"a">, Button<"b">>

#--- missing.rl
import base
map to_scene:
    Game -> Label<Text{}>

#--- conflict.rl
import base
map to_scene:
    Game -> Button<"a">
map events:
    Button<"a"> -> OnClick<GameFinish>

#--- inline.rl
import base
map to_scene:
    Game -> WithEvents<Button<"a">, OnClick<GameFinish>>

#--- first.rl
import base
using Group = Row<Button<"a">, Button<"b">>
fun is_clickable(Group kind):
    return
map to_scene:
    Game -> Group
