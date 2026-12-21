# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: rlc %s -i %stdlib --interpret=inspect_paths -o %t.out
# UNSUPPORTED: interpret

import ui.inspect
import action

cls Stats:
    Int health
    Int ammo

@classes
act play() -> Game:
    frm stats : Stats
    frm squads : Stats[3][2]
    act select(Int x, Int y)

map to_scene:
    Game.squads -> Grid2D
    Stats.health -> Button<"health">
    Stats.ammo -> Button<"ammo">
    Game.stats.health -> Button<"player">
    Path<Game, "squads", Int, Int> -> Field<"health", Button<"unit">>

map simulation_events:
    for<Y, X> Game.squads[Y][X].health -> OnClick<GameSelect, X, Y>

# A rule on a path wins over a rule on the type of the field.
# CHECK-LABEL: class StatsHealthTitled(Titled):
# CHECK: child = (PlayerButton, "health")
# CHECK-LABEL: class StatsAmmoTitled(Titled):
# CHECK: child = (AmmoButton, "ammo")
# CHECK-LABEL: class UnitButton(Button):
# CHECK: x = self.indices[1]
# CHECK-NEXT: y = self.indices[0]
# CHECK-NEXT: action = state.module.GameSelect()
# CHECK-LABEL: class SquadsGrid(Grid):
# CHECK: item = (UnitButton, "health")

fun inspect_paths() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 1, "only units should be clickable")
    let args = targets.get(0).clicks.get(0).arguments
    assert(args.get(0).terms.get(0).position == 1, "expected column")
    assert(args.get(1).terms.get(0).position == 0, "expected row")
    return 0
