# RUN: rlc %s -i %stdlib --interpret=inspect_events -o %t
# UNSUPPORTED: interpret

# Resolve the same scene without loading a renderer.
import ui.bindings

cls Game:
    Bool moved

fun move(Game game, Int x):
    game.moved = true

using X = Index<"x">
using Tile = Button<"move">

map events:
    Tile -> OnClick<Callback<move>, X>

fun inspect_events() -> Int:
    let scope : UIScope<Game>
    let grid : Grid<3, X>
    let tile : Tile
    bind_indices(grid, scope, 2, 0)
    let clicks = kind_events(scope, tile)
    assert(clicks.size() == 1, "expected one event")
    assert(clicks.get(0).callback, "expected a callback")
    assert(clicks.get(0).arguments.get(0).terms.get(0).position == 0, "wrong binding")
    unbind_indices(scope, 0)
    assert(scope.names.size() == 0, "binding escaped scope")
    return 0
