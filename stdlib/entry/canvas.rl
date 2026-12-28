# The generator of the interface of a game for a browser, as JavaScript classes that draw
# on a canvas: `rlc GAME.rl --interpret=canvas -o FILE.mjs`.

import string
import ui.interface

# Returns the source of the interface, in JavaScript.
fun<G> canvas(G game) -> String:
    return javascript_classes(game)
