# The generator of the class based pygame interface (ui/python_classes.rl).
# Like pygame_entry.rl, it is added to the command line next to the game.

import ui.python_classes

fun emit_ui() -> String:
    let game : Game
    return python_classes(game)
