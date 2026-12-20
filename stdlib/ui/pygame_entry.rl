# The generator that rlc-pygame runs. Like learn.rl, it is added to the
# command line next to the game, which declares Game.

import ui.pygame

fun emit_ui() -> String:
    let game : Game
    return pygame_tree(game)
