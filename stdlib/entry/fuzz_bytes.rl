# The fuzz mode `bytes`. It makes actions out of any bytes and skips those that are
# not legal. Use it when the actions cannot be listed, as with an argument that is an
# `Int`.

import action
import collections.vector
import entry.fuzzing
import serialization.print

# Plays the actions that the bytes of `input` spell. The program stops when a
# function of the game fails.
fun<Playable G, A> fuzz_bytes(G game, A any, Vector<Byte> input, Int printed):
    let current = game
    check_game(current)
    let position = 0
    while position < input.size():
        if current.is_done():
            return
        if !parse_action_optimized(any, input, position):
            return
        if any is ApplicableTo<G>:
            if can apply(any, current):
                if printed == PRINT_ACTIONS:
                    print(any)
                apply(any, current)
                check_game(current)
