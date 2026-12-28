# The fuzz mode `legal`, which is the default. It lists the actions that are legal
# and plays one of them, so every step is a move of the game.

import action
import enumeration
import entry.fuzzing
import serialization.print
import collections.vector

# Plays the legal actions that the bytes of `input` pick. The program stops when a
# function of the game fails, and when nothing is legal but the game is not over.
fun<Playable G, A, Groups> fuzz_legal(G game, A any, Groups groups, Vector<Byte> input, Int printed):
    let errors = get_enumeration_errors(any)
    if errors.size() != 0:
        print(errors)
        assert(false, "these actions cannot be listed, use --fuzz-mode=bytes")
    # lists only the actions of the place where the game is waiting
    let candidates : ActionGroupCache<Groups, A>
    let current = game
    check_game(current)
    let position = 0
    while position < input.size():
        if current.is_done():
            return
        ref moves = candidates.get(resume_index_of(current))
        let valid = make_valid_actions_vector(moves, current)
        get_valid_actions(valid, moves, current)
        let legal : Vector<Int>
        let i = 0
        while i < moves.size():
            if valid.get(i) == byte(1):
                legal.append(i)
            i = i + 1
        if legal.size() == 0:
            print(current)
            assert(false, "no action is legal, but the game is not over")
        ref chosen = moves.get(legal.get(parse_choice(legal.size(), input, position)))
        if printed == PRINT_ACTIONS:
            print(chosen)
        if chosen is ApplicableTo<G>:
            apply(chosen, current)
        check_game(current)
