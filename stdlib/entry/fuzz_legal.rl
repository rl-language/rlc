# The fuzz mode `legal`, which is the default. It lists the actions that are legal
# and plays one of them, so every step is a move of the game.

import action
import enumeration
import entry.choices
import serialization.print
import string
import collections.vector

# Plays the legal actions that `choices` picks. The program stops when a function of
# the game fails, and when nothing is legal but the game is not over. Without an
# input it starts again when a game ends.
fun<Playable G, A> fuzz_legal(G game, A any, Choices choices) -> Int:
    let errors = get_enumeration_errors(any)
    if errors.size() != 0:
        print(errors)
        assert(false, "these actions cannot be listed, use --fuzz-mode=bytes")
    let moves = enumerate(any)
    let current = game
    check_game(current)
    while choices.next():
        if current.is_done():
            if choices.has_input():
                return 0
            choices.remark("the game is over, this is a new one"s)
            current = game
        let legal = legal_positions(moves, current)
        if legal.size() == 0:
            print(current)
            assert(false, "no action is legal, but the game is not over")
        ref chosen = moves.get(legal.get(choices.choose(legal.size())))
        if choices.prints_actions():
            print(chosen)
        if chosen is ApplicableTo<G>:
            apply(chosen, current)
        check_game(current)
    return 0

# Returns the positions of the actions that are legal now.
fun<G, A> legal_positions(Vector<A> moves, G game) -> Vector<Int>:
    let positions : Vector<Int>
    let i = 0
    while i < moves.size():
        ref candidate = moves.get(i)
        if candidate is ApplicableTo<G>:
            if can apply(candidate, game):
                positions.append(i)
        i = i + 1
    return positions
