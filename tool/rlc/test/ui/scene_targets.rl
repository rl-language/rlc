# Lists what can be clicked in the interface of a game, to test it without
# drawing.

import ui.interface

# Returns the widgets that take clicks, each before those inside of it. A
# collection is visited once, with an element that stands for all, so this
# works also when it is empty. The arguments of the clicks are written as in
# Python.
fun<G> resolve_scene(G game) -> Vector<SceneTarget>:
    let out : Emitter<G, Language::python>
    emit_game(out, game)
    return out.targets
