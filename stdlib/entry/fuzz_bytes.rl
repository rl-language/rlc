# The fuzz mode `bytes`. It makes actions out of any bytes and skips those that are
# not legal. Use it when the actions cannot be listed, as with an argument that is an
# `Int`.

import action
import entry.choices
import serialization.print
import string

# Plays the actions that `choices` spells, byte after byte. The program stops when a
# function of the game fails. Without an input it starts again when a game ends.
fun<Playable G, A> fuzz_bytes(G game, A any, Choices choices) -> Int:
    let current = game
    check_game(current)
    while choices.next():
        if current.is_done():
            if choices.has_input():
                return 0
            choices.remark("the game is over, this is a new one"s)
            current = game
        if !choices.read_action(any):
            return 0
        if any is ApplicableTo<G>:
            if can apply(any, current):
                if choices.prints_actions():
                    print(any)
                apply(any, current)
                check_game(current)
    return 0
