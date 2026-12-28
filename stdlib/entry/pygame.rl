# The generator that `rlc-pygame` runs, which writes the interface of a game as Python
# classes for pygame: `rlc GAME.rl --interpret=pygame -o FILE.py`.

import string
import ui.interface

# Returns the source of the interface, in Python.
fun<G> pygame(G game) -> String:
    return python_classes(game)
