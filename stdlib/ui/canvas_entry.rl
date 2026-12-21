# The generator of the canvas interface (ui/javascript_classes.rl). Like
# pygame_entry.rl, it is added to the command line next to the game.

import ui.javascript_classes

fun emit_ui() -> String:
    let game : Game
    return javascript_classes(game)
