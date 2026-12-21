# RUN: rlc %S/../examples/space_hulk/ui.rl %s -i %stdlib -i %S/../examples/space_hulk --interpret=inspect_board -o %t
# RUN: rlc %S/callback.rl %s -i %stdlib -i %S/.. --interpret=inspect_inline -o %t
# UNSUPPORTED: interpret

import ui.inspect

fun inspect_board() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 5, "expected tiles, pieces and three buttons")
    assert(targets.get(0).indices.size() == 2, "missing tile coordinates")
    assert(targets.get(0).clicks.get(0).callback, "missing place_at")
    assert(targets.get(1).indices.size() == 1, "unit lost its index")
    assert(targets.get(1).clicks.size() == 2, "missing unit actions")
    assert(targets.get(2).indices.size() == 0, "indices leaked into status")
    return 0

fun inspect_inline() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 1, "expected one handler")
    assert(targets.get(0).clicks.get(0).button == 3, "missing right click")
    assert(targets.get(0).clicks.get(0).arguments.get(0).terms.get(0).position == 1, "expected row first")
    return 0
