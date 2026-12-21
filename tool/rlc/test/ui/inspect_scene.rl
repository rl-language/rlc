# RUN: rlc %S/../examples/space_hulk/ui.rl %s -i %stdlib -i %S/../examples/space_hulk --interpret=inspect_board -o %t
# RUN: rlc %S/callback.rl %s -i %stdlib -i %S/.. --interpret=inspect_inline -o %t
# RUN: rlc %S/dual_traversal.rl %s -i %stdlib -i %S/.. --interpret=inspect_dual -o %t
# UNSUPPORTED: interpret

import ui.inspect

fun inspect_board() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 16, "expected tiles, pieces and fourteen buttons")
    let coordinates = targets.get(0).clicks.get(0).arguments
    assert(coordinates.get(0).terms.get(0).position == 1, "missing tile column")
    assert(coordinates.get(1).terms.get(0).position == 0, "missing tile row")
    assert(targets.get(0).clicks.get(0).callback, "missing place_at")
    let units = targets.get(1).clicks
    assert(units.size() == 2, "missing unit clicks")
    assert(units.get(0).select, "a left click on a unit should select it")
    let unit = units.get(0).arguments.get(0).terms.get(0)
    assert(unit.path_index and unit.position == 0, "unit lost its index")
    let shooter = units.get(1).arguments.get(0).terms.get(0)
    assert(shooter.position == -2 and s(shooter.selection) == "unit", "the shooter should be the selected unit")
    let target = units.get(1).arguments.get(1).terms.get(0)
    assert(target.path_index and target.position == 0, "the target should be the clicked unit")
    assert(targets.get(2).indices.size() == 0, "indices leaked into the orders")
    let order = targets.get(2).clicks.get(0).arguments.get(0).terms.get(0)
    assert(order.position == -2, "the orders should act on the selected unit")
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
