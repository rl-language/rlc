# RUN: rlc %S/../examples/space_hulk/ui.rl %s -i %stdlib -i %S/../examples/space_hulk --interpret=inspect_board -o %t
# RUN: rlc %S/action_from.rl %s -i %stdlib -i %S/.. --interpret=inspect_inline -o %t
# RUN: rlc %S/dual_traversal.rl %s -i %stdlib -i %S/.. --interpret=inspect_dual -o %t
# RUN: rlc %S/action_buttons.rl %s -i %stdlib --interpret=inspect_buttons -o %t
# RUN: rlc %S/harbor/harbor_ui.rl %s -i %stdlib -i %S/harbor --interpret=inspect_spots -o %t
# UNSUPPORTED: interpret

import scene_targets

fun inspect_board() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 31, "expected tiles, the units on the map and in the row, and twenty-eight buttons")
    let tile = targets.get(0).clicks.get(0)
    assert(tile.arguments.get(0).code == "call(state, \"spawn_index\", self.indices[1], self.indices[0])", "wrong spawn_index")
    let units = targets.get(1).clicks
    assert(units.size() == 2, "missing unit clicks")
    assert(units.get(0).select, "a left click on a unit should select it")
    assert(units.get(0).arguments.get(0).code == "self.indices[0]", "unit lost its index")
    let shooter = units.get(1).arguments.get(0)
    assert(shooter.optional and shooter.code == "selected(state, \"unit\")", "the shooter should be the selected unit")
    assert(units.get(1).arguments.get(1).code == "self.indices[0]", "the target should be the clicked unit")
    assert(targets.get(2).clicks.size() == 2, "the units in the row have the same clicks")
    assert(targets.get(3).clicks.get(0).arguments.get(0).optional, "the orders should act on the selected unit")
    return 0

fun inspect_inline() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 1, "expected one handler")
    assert(targets.get(0).clicks.get(0).button == 3, "missing right click")
    assert(targets.get(0).clicks.get(0).arguments.get(0).code == "self.indices[0]", "expected row first")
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

fun inspect_buttons() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 2 + 2 + 3 + 1 + 2 + 1 + 1, "a target for each button and one for the slots")
    let give = targets.get(4).clicks.get(0)
    assert(s(give.name) == "GameGive", "expected the first button of give")
    assert(give.arguments.get(0).code == "2", "the numbers start from the smallest")
    return 0

fun inspect_spots() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 3, "one target for each kind of spot, and the button")
    let post = targets.get(1).clicks.get(0)
    assert(s(post.name) == "GamePost", "expected the spots of the guards")
    assert(post.arguments.size() == 2, "missing an argument")
    assert(post.arguments.get(0).code == "self.choices[0]", "the guard is a value of the spot")
    assert(post.arguments.get(1).code == "self.choices[1]", "the place is the second value of the spot")
    return 0
