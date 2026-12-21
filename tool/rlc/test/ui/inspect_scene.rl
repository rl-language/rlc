# RUN: rlc %S/../examples/space_hulk/ui.rl %s -i %stdlib -i %S/../examples/space_hulk --interpret=inspect_board -o %t
# RUN: rlc %S/callback.rl %s -i %stdlib -i %S/.. --interpret=inspect_inline -o %t
# RUN: rlc %S/dual_traversal.rl %s -i %stdlib -i %S/.. --interpret=inspect_dual -o %t
# UNSUPPORTED: interpret

import ui.inspect

fun inspect_board() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 5, "expected tiles, pieces and three buttons")
    let coordinates = targets.get(0).clicks.get(0).arguments
    assert(coordinates.get(0).terms.get(0).position == 1, "missing tile column")
    assert(coordinates.get(1).terms.get(0).position == 0, "missing tile row")
    assert(targets.get(0).clicks.get(0).callback, "missing place_at")
    let unit = targets.get(1).clicks.get(0).arguments.get(0).terms.get(0)
    assert(unit.path_index and unit.position == 0, "unit lost its index")
    assert(targets.get(1).clicks.size() == 2, "missing unit actions")
    assert(targets.get(2).indices.size() == 0, "indices leaked into status")
    return 0

fun inspect_inline() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 1, "expected one handler")
    assert(targets.get(0).clicks.get(0).button == 3, "missing right click")
    assert(targets.get(0).clicks.get(0).arguments.get(0).terms.get(0).position == 0, "expected row first")
    return 0

fun inspect_dual() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 1, "one target for all cells")
    let clicks = targets.get(0).clicks
    assert(clicks.size() == 2, "expected both simulation rules")
    assert(clicks.get(0).button == 3, "missing cell handler")
    assert(clicks.get(1).button == 1, "missing board handler")
    return 0
