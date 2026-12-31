# How a fuzz mode finds a legal action without listing all of them.
#
# `enumerate` combines all the values of all the arguments of an action, which are
# many when one is a place on a board. A validator of the action can help: if the
# game says how to turn random bytes into an argument that it accepts, with a
# function `from_random`, the values of that argument are not listed.
#
#     act move_to(BInt<0, 30> unit, Place place) {reach_of(board, unit)}
#
#     fun from_random(Reach reach, Place out, Vector<Byte> random, Int index, Game game):
#         out.x = reach.x + parse_choice(reach.size, random, index)
#
# `fuzzer_enumerate` then lists 30 actions `move_to`, one for each unit and all
# with the same place, and `fuzzer_complete` looks for a place for one of them.

import action
import enumeration
import collections.vector
import serialization.to_byte_vector
import string

# A validator that can produce an argument of type `Arg` for the actions it is a
# condition of. It writes it in `out`, which should be one that it accepts, but can
# be any: the fuzzer always asks `can apply`.
#
# The bytes are read from `index` on, as `parse_choice` does. The same bytes must
# always give the same argument, otherwise an input that found a mistake cannot be
# played again.
trait<Arg, G, V> FromRandom:
    fun from_random(V validator, Arg out, Vector<Byte> random, Int index, G game)

# An action of a game whose validators are of type `S`. `validators_of` returns a
# different type for each action, so a template has to look for it in
# `AnyGameValidators`, which has all of them.
trait<S, G, K> ValidatedBy:
    fun validators_of(K action, G game) -> S

# How many times `fuzzer_complete` tries before it gives up.
const FUZZER_TRIES = 8

# Calls from_random if value is a validator that has it for argument. Of the ones
# that do, wanted says which is called, and count is how many there were before.
# With wanted at -1 it only counts them.
fun<V, Arg, G> _from_random(V value, Arg argument, Int wanted, Int count, Vector<Byte> input, Int index, G game):
    if value is Alternative:
        for kind of value:
            using Kind = type(kind)
            if value is Kind:
                _from_random(value, argument, wanted, count, input, index, game)
    else:
        if value is FromRandom<Arg, G>:
            if count == wanted:
                value.from_random(argument, input, index, game)
            count = count + 1

# The same for all the validators of an action, which are the fields of the class
# that validators_of returns, or of one of the classes if it is an alternative.
fun<S, Arg, G> _from_random_of(S validators, Arg argument, Int wanted, Int count, Vector<Byte> input, Int index, G game):
    if validators is Alternative:
        for kind of validators:
            using Kind = type(kind)
            if validators is Kind:
                _from_random_of(validators, argument, wanted, count, input, index, game)
    else:
        for validator of validators:
            _from_random(validator, argument, wanted, count, input, index, game)

# Whether a value of type V, or of one of its alternatives, has from_random.
fun<V, Arg, G> _has_from_random(V value, Arg argument, G game) -> Bool:
    if value is Alternative:
        for kind of value:
            using Kind = type(kind)
            let other : Kind
            if _has_from_random(other, argument, game):
                return true
        return false
    else:
        return value is FromRandom<Arg, G>

# Whether one of the validators can produce the argument. It looks only at types.
fun<S, Arg, G> _is_missing(S validators, Arg argument, G game) -> Bool:
    if validators is Alternative:
        for kind of validators:
            using Kind = type(kind)
            let other : Kind
            if _is_missing(other, argument, game):
                return true
        return false
    else:
        for validator of validators:
            if _has_from_random(validator, argument, game):
                return true
        return false

fun<S, K, G> _is_incomplete_with(S validators, K action, G game) -> Bool:
    for argument of action:
        if _is_missing(validators, argument, game):
            return true
    return false

# Whether `fuzzer_enumerate` leaves out some arguments of the action. `any` is an
# `AnyGameValidators`, here and below, and only its type matters.
fun<K, G, Any> fuzzer_is_incomplete(K action, G game, Any any) -> Bool:
    for kind of any:
        using Kind = type(kind)
        if action is ValidatedBy<Kind, G>:
            let validators : Kind
            return _is_incomplete_with(validators, action, game)
    return false

# What `get_enumeration_errors` returns, without the arguments that a validator can
# produce. `action` is an `AnyGameAction`.
fun<A, G, Any> fuzzer_enumeration_errors(A action, G game, Any any) -> String:
    let out : String
    for name, kind of action:
        using Kind = type(kind)
        let one : Kind
        if fuzzer_is_incomplete(one, game, any):
            _missing_errors(one, game, any, out, s(name))
        else:
            let context : Vector<String>
            context.append(s(name))
            get_enumeration_errors_impl(one, out, context)
    return out

fun<K, G, Any> _missing_errors(K action, G game, Any any, String out, String action_name):
    for kind of any:
        using Kind = type(kind)
        if action is ValidatedBy<Kind, G>:
            let validators : Kind
            for name, argument of action:
                if !_is_missing(validators, argument, game):
                    let context : Vector<String>
                    context.append(action_name)
                    context.append(s(name))
                    get_enumeration_errors_impl(argument, out, context)

# Appends to `out` the values of an action, as `enumerate` does, but with a single
# one for each argument that a validator can produce: the one it has in `action`.
# If there are none, these are all the actions.
fun<K, G, Any> fuzzer_enumerate(K action, G game, Any any, Vector<K> out):
    for kind of any:
        using Kind = type(kind)
        if action is ValidatedBy<Kind, G>:
            let validators : Kind
            _enumerate_with(validators, action, game, out)

fun<S, K, G> _enumerate_with(S validators, K action, G game, Vector<K> out):
    let combined : Vector<K>
    combined.append(action)
    let position = 0
    for argument of action:
        if !_is_missing(validators, argument, game):
            let empty = argument
            let values = enumerate(empty)
            let next : Vector<K>
            for one in combined:
                for value in values:
                    let copy = one
                    _set_argument(copy, position, value)
                    next.append(copy)
            combined = next
        position = position + 1
    for one in combined:
        out.append(one)

fun<K, T> _set_argument(K action, Int position, T value):
    let current = 0
    for argument of action:
        if argument is T:
            if current == position:
                argument = value
        current = current + 1

# Whether the validators of the action were built. They are not when a condition
# before them is false, and then no value of the missing arguments is legal.
fun<K, G, Any> fuzzer_can_complete(K action, G game, Any any) -> Bool:
    for kind of any:
        using Kind = type(kind)
        if action is ValidatedBy<Kind, G>:
            return _is_built(validators_of(action, game))
    return false

fun<S> _is_built(S validators) -> Bool:
    if validators is Alternative:
        for kind of validators:
            using Kind = type(kind)
            if validators is Kind:
                return _is_built(validators)
        return false
    else:
        for validator of validators:
            if !(validator is Bool):
                return true
        return false

# Looks for values of the arguments that `fuzzer_enumerate` left out, with which
# `action` can be applied to `game`. Returns false if it does not find them, which
# does not mean that there are none.
#
# Each try gives a value to all of them. The first reads them from the bytes, so
# that no legal action is out of reach. The others ask the validators, and the bytes
# say which one when many produce the same argument.
fun<K, G, Any> fuzzer_complete(K action, G game, Any any, Vector<Byte> input, Int index) -> Bool:
    for kind of any:
        using Kind = type(kind)
        if action is ValidatedBy<Kind, G>:
            return _complete_with(validators_of(action, game), action, game, input, index)
    return false

fun<S, K, G> _complete_with(S validators, K action, G game, Vector<Byte> input, Int index) -> Bool:
    let tried = 0
    while tried != FUZZER_TRIES:
        for argument of action:
            if _is_missing(validators, argument, game):
                if tried == 0:
                    from_byte_vector(argument, input, index)
                else:
                    let count = 0
                    _from_random_of(validators, argument, -1, count, input, index, game)
                    if count != 0:
                        let wanted = 0
                        if count != 1:
                            wanted = parse_choice(count, input, index)
                        count = 0
                        _from_random_of(validators, argument, wanted, count, input, index, game)
        if action is ApplicableTo<G>:
            if can apply(action, game):
                return true
        tried = tried + 1
    return false

# What `fuzzer_enumerate` lists for the actions that can wait together. The ones
# with nothing to look for are apart, since `can apply` is enough for them.
cls<A> FuzzerChoices:
    Vector<A> complete
    Vector<A> incomplete
    Bool filled

# Lists the actions of the group that is at `wanted` in `groups`, which is a
# `ResumptionGameAction`.
fun<Groups, A, G, Any> fill_fuzzer_choices(FuzzerChoices<A> choices, Groups groups, Int wanted, G game, Any any):
    choices.filled = true
    let current = 0
    for group of groups:
        if current == wanted:
            _fill_from_group(choices, group, game, any)
        current = current + 1

fun<Group, A, G, Any> _fill_from_group(FuzzerChoices<A> choices, Group group, G game, Any any):
    for kind of group:
        using Kind = type(kind)
        let action : Kind
        let values : Vector<Kind>
        fuzzer_enumerate(action, game, any, values)
        let is_incomplete = fuzzer_is_incomplete(action, game, any)
        for value in values:
            let choice : A
            choice = value
            if is_incomplete:
                choices.incomplete.append(choice)
            else:
                choices.complete.append(choice)
