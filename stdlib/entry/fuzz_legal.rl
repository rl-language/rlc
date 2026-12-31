# The fuzz mode `legal`, which is the default. It looks for the actions that are
# legal and plays one of them, so every step is a move of the game.
#
# It lists the actions and asks `can apply` about each. When a validator can produce
# an argument, with a function `from_random`, the values of that argument are not
# listed: see `random_action`.

import action
import entry.fuzzing
import random_action
import serialization.print
import collections.vector

# Plays the legal actions that the bytes of `input` pick. The program stops when a
# function of the game fails, and when nothing is legal but the game is not over.
fun<Playable G, A, Groups, Any> fuzz_legal(G game, A any, Groups groups, Any validators, Vector<Byte> input, Int printed):
    let errors = partial_enumeration_errors(any, game, validators)
    if errors.size() != 0:
        print(errors)
        assert(false, "these actions cannot be listed, use --fuzz-mode=bytes")
    let picker : RandomActions<Groups, A>
    let current = game
    check_game(current)
    let position = 0
    while position < input.size():
        if current.is_done():
            return
        let chosen : A
        let found = picker.pick(current, validators, input, position, chosen)
        if !found and picker.misses_some(current, validators):
            if position >= input.size():
                return
            # the validators did not find any, which does not prove anything
            found = picker.pick_from_all(current, input, position, chosen)
            if found and printed == PRINT_ACTIONS:
                print("no from_random found this action:")
        if !found:
            print(current)
            assert(false, "no action is legal, but the game is not over")
        if printed == PRINT_ACTIONS:
            print(chosen)
        if chosen is ApplicableTo<G>:
            apply(chosen, current)
        check_game(current)
