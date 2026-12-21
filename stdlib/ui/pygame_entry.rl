# The generator that rlc-pygame runs, which writes the interface of the game
# as Python classes for pygame (ui/python_classes.rl). Like learn.rl, it is
# added to the command line next to the game, which declares Game.

import ui.python_classes

fun emit_ui() -> String:
    let game : Game
    return python_classes(game)
