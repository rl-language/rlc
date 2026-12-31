# `rlc GAME.rl --interpret=show` prints the first screen of the interface of a game as
# text, with what each click does.

import collections.vector
import string
import ui.interface
import ui.play

# Returns the first screen, as somebody sees it who only knows what everyone knows.
fun<G, A, Groups, Any> show(G game, A any, Groups groups, Any validators) -> String:
    check_interface(game)
    let screen : Screen<A>
    return screen_text(screen, game, known_actions(game, any, groups, validators))
