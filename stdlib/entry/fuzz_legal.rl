# The fuzz mode `legal`, which is the default. It looks for the actions that are
# legal and plays one of them, so every step is a move of the game.
#
# It lists the actions and asks `can apply` about each. When a validator can produce
# an argument, with a function `from_random`, the values of that argument are not
# listed: see `entry.fuzzer_choices`.

import action
import enumeration
import entry.fuzzing
import entry.fuzzer_choices
import serialization.print
import collections.vector

# Plays the legal actions that the bytes of `input` pick. The program stops when a
# function of the game fails, and when nothing is legal but the game is not over.
fun<Playable G, A, Groups, Any> fuzz_legal(G game, A any, Groups groups, Any validators, Vector<Byte> input, Int printed):
    let errors = fuzzer_enumeration_errors(any, game, validators)
    if errors.size() != 0:
        print(errors)
        assert(false, "these actions cannot be listed, use --fuzz-mode=bytes")
    # both list only the actions of the place where the game is waiting
    let all : ActionGroupCache<Groups, A>
    let choices : Vector<FuzzerChoices<A>>
    choices.resize(count_action_groups(groups))
    let current = game
    check_game(current)
    let position = 0
    while position < input.size():
        if current.is_done():
            return
        let group = -1
        if groups is ResumptionGroups:
            group = resumption_group(groups, resume_index_of(current))
        let chosen : A
        let found = false
        if group != -1:
            if !choices[group].filled:
                fill_fuzzer_choices(choices[group], groups, group, current, validators)
            found = _choose(choices[group], current, validators, input, position, chosen)
            if !found and choices[group].incomplete.size() != 0:
                if position >= input.size():
                    return
                # the validators did not find any, which does not prove anything
                found = _choose_from_all(all.get(resume_index_of(current)), current, input, position, chosen)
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

# Picks one of the actions that are legal. Returns false if there are none.
fun<G, A> _choose_from_all(Vector<A> moves, G game, Vector<Byte> input, Int position, A chosen) -> Bool:
    let legal = _legal_ones(moves, game)
    if legal.size() == 0:
        return false
    chosen = moves.get(legal.get(parse_choice(legal.size(), input, position)))
    return true

# The positions of the actions that are legal.
fun<G, A> _legal_ones(Vector<A> moves, G game) -> Vector<Int>:
    let valid = make_valid_actions_vector(moves, game)
    get_valid_actions(valid, moves, game)
    let legal : Vector<Int>
    let i = 0
    while i < moves.size():
        if valid.get(i) == byte(1):
            legal.append(i)
        i = i + 1
    return legal

# Picks one of the choices, and looks for the arguments that it misses. When it does
# not find them it picks another one. Returns false if none is left.
fun<G, A, Any> _choose(FuzzerChoices<A> choices, G game, Any validators, Vector<Byte> input, Int position, A chosen) -> Bool:
    # the incomplete ones come after the complete ones
    let left = _legal_ones(choices.complete, game)
    let complete = choices.complete.size()
    let i = 0
    while i < choices.incomplete.size():
        if _can_complete_any(choices.incomplete[i], game, validators):
            left.append(complete + i)
        i = i + 1
    while left.size() != 0:
        let picked = parse_choice(left.size(), input, position)
        let index = left[picked]
        if index < complete:
            chosen = choices.complete[index]
            return true
        chosen = choices.incomplete[index - complete]
        if _complete_any(chosen, game, validators, input, position):
            return true
        left.erase(picked)
    return false

fun<G, A, Any> _can_complete_any(A action, G game, Any validators) -> Bool:
    for kind of action:
        using Kind = type(kind)
        if action is Kind:
            return fuzzer_can_complete(action, game, validators)
    return false

fun<G, A, Any> _complete_any(A action, G game, Any validators, Vector<Byte> input, Int position) -> Bool:
    for kind of action:
        using Kind = type(kind)
        if action is Kind:
            return fuzzer_complete(action, game, validators, input, position)
    return false
