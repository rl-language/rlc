# The canvas interface with the source positions of its rules, for an editor
# that opens them: `rlc GAME.rl --interpret=canvas_editor -o FILE.mjs`.
# sourceAt of stdlib/ui/canvas/base.mjs finds the one under the mouse.

import string
import ui.interface

fun<G> canvas_editor(G game) -> String:
    return javascript_classes_with_sources(game)
