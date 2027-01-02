# Finds legal actions without listing all of them. The fuzz mode `legal`, `rlc-random`
# and `--interpret=show` use it.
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
# `enumerate_partially` then lists 30 actions `move_to`, one for each unit and all
# with the same place, and `complete_action` looks for a place for one of them.

import action
import algorithms.equal
import enumeration
import collections.vector
import serialization.print
import serialization.to_byte_vector
import string

# A validator that can produce an argument of type `Arg` for the actions it is a
# condition of. It writes it in `out`, which should be one that it accepts, but can
# be any: `can apply` is always asked.
#
# The bytes are read from `index` on, as `parse_choice` does. The same bytes must
# always give the same argument, otherwise an input that found a mistake cannot be
# played again.
#
# It can read as many bytes as `max_byte_size_of` returns for the argument, such as 8
# for an `Int`, and the program stops if it reads more. So `Arg` must have a maximum size:
# a `BoundedVector` is fine, and a `Vector` or a `String` is not.
trait<Arg, G, V> FromRandom:
    fun from_random(V validator, Arg out, Vector<Byte> random, Int index, G game)

# An action of a game whose validators are of type `S`. `validators_of` returns a
# different type for each action, so a template has to look for it in
# `AnyGameValidators`, which has all of them.
trait<S, G, K> ValidatedBy:
    fun validators_of(K action, G game) -> S

# How many times `complete_action` tries before it gives up.
const COMPLETION_TRIES = 8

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

# The functions with `type` parameters are evaluated by the compiler, which then drops
# the branches that are not taken. So the functions that look for arguments are compiled
# only for the actions that need them.

# Whether a value of type V, or of one of its alternatives, has from_random.
fun _has_from_random(type V, type Arg, type G) -> Bool:
    if is_alternative(V):
        for Kind in alternative_types(V):
            if _has_from_random(Kind, Arg, G):
                return true
        return false
    return V is FromRandom<Arg, G>

# Whether one of the validators can produce the argument. S is what validators_of
# returns.
fun _is_missing(type S, type Arg, type G) -> Bool:
    if is_alternative(S):
        for Kind in alternative_types(S):
            if _is_missing(Kind, Arg, G):
                return true
        return false
    for V in field_types(S):
        if _has_from_random(V, Arg, G):
            return true
    return false

# Whether a validator can produce one of the arguments of an action of type K.
fun _has_missing(type K, type G, type Any) -> Bool:
    for S in alternative_types(Any):
        if K is ValidatedBy<S, G>:
            for Arg in field_types(K):
                if _is_missing(S, Arg, G):
                    return true
            return false
    return false

# Whether that is false for all the actions in A, which is an alternative. It is not
# written with a `!` where it is used, since the compiler would keep both branches.
fun _none_has_missing(type A, type G, type Any) -> Bool:
    for K in alternative_types(A):
        if _has_missing(K, G, Any):
            return false
    return true

# Whether `enumerate_partially` leaves out some arguments of the action. `any` is an
# `AnyGameValidators`, here and below, and only its type matters.
fun<K, G, Any> is_incomplete(K action, G game, Any any) -> Bool:
    return _has_missing(K, G, Any)

# A validator supplies the value instead of enumerating it. Its encoding
# must still be bounded. A user's max_byte_size must be called at run time.
fun _known_byte_bound(type T) -> Bool:
    return T is Int or T is Float or T is Bool or T is Byte

fun<Int Low, Int High> _known_byte_bound(type<BInt<Low, High>> T) -> Bool:
    return true

fun<Int Low, Int High> _known_byte_bound(type<LinearlyDistributedInt<Low, High>> T) -> Bool:
    return true

fun _needs_kind_check(type K, type G, type Any) -> Bool:
    if _has_missing(K, G, Any):
        for S in alternative_types(Any):
            if K is ValidatedBy<S, G>:
                for Arg in field_types(K):
                    if _is_missing(S, Arg, G):
                        if !_known_byte_bound(Arg):
                            return true
                    else if needs_enumeration_check(Arg):
                        return true
        return false
    return needs_enumeration_check(K)

# Whether all the arguments can be listed or supplied by validators
# without checking any values at run time.
fun is_surely_partially_enumerable(type A, type G, type Any) -> Bool:
    if _none_has_missing(A, G, Any):
        return is_surely_enumerable(A)
    for K in alternative_types(A):
        if _needs_kind_check(K, G, Any):
            return false
    return true

# What `get_enumeration_errors` returns, without the arguments that a validator can
# produce. `action` is an `AnyGameAction`.
fun<A, G, Any> partial_enumeration_errors(A action, G game, Any any) -> String:
    if _none_has_missing(A, G, Any):
        return get_enumeration_errors(action)
    let out : String
    for kind of action:
        using Kind = type(kind)
        if _needs_kind_check(Kind, G, Any):
            let one : A
            let empty : Kind
            one = empty
            out.append(_errors_of(one, game, any))
    return out

# Prints what `partial_enumeration_errors` returns. Returns true if there was nothing to
# print.
fun<A, G, Any> print_partial_enumeration_errors(A action, G game, Any any) -> Bool:
    if is_surely_partially_enumerable(A, G, Any):
        return true
    let errors = partial_enumeration_errors(action, game, any)
    if errors.size() == 0:
        return true
    print(errors)
    return false

# The same as `partial_enumeration_errors`, only for the kind of action that `action`
# holds.
fun<A, G, Any> _errors_of(A action, G game, Any any) -> String:
    let out : String
    for name, kind of action:
        using Kind = type(kind)
        if _needs_kind_check(Kind, G, Any):
            if action is Kind:
                if _has_missing(Kind, G, Any):
                    _missing_errors(action, game, any, out, s(name))
                else:
                    let context : Vector<String>
                    context.append(s(name))
                    get_enumeration_errors_impl(action, out, context)
    return out

fun<K, G, Any> _missing_errors(K action, G game, Any any, String out, String action_name):
    for kind of any:
        using Kind = type(kind)
        if action is ValidatedBy<Kind, G>:
            for name, argument of action:
                using Arg = type(argument)
                if _is_missing(Kind, Arg, G):
                    if max_byte_size_of(argument) == -1:
                        out.append("ERROR: "s + action_name + "."s + s(name) + " has no maximum size, so from_random cannot produce it. Replace a Vector or a String with a BoundedVector.\n"s)
                else if needs_enumeration_check(Arg):
                    let context : Vector<String>
                    context.append(action_name)
                    context.append(s(name))
                    get_enumeration_errors_impl(argument, out, context)


# Appends to `out` the values of an action, as `enumerate` does, but with a single
# one for each argument that a validator can produce: the one it has in `action`.
# If there are none, these are all the actions.
fun<K, G, Any> enumerate_partially(K action, G game, Any any, Vector<K> out):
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
        using Arg = type(argument)
        if !_is_missing(S, Arg, G):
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
fun<K, G, Any> can_complete(K action, G game, Any any) -> Bool:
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

# Looks for values of the arguments that `enumerate_partially` left out, with which
# `action` can be applied to `game`. Returns false if it does not find them, which
# does not mean that there are none.
#
# Each try gives a value to all of them. The first reads them from the bytes, so
# that no legal action is out of reach. The others ask the validators, and the bytes
# say which one when many produce the same argument.
fun<K, G, Any> complete_action(K action, G game, Any any, Vector<Byte> input, Int index) -> Bool:
    for kind of any:
        using Kind = type(kind)
        if action is ValidatedBy<Kind, G>:
            return _complete_with(validators_of(action, game), action, game, input, index)
    return false

fun<S, K, G> _complete_with(S validators, K action, G game, Vector<Byte> input, Int index) -> Bool:
    let tried = 0
    while tried != COMPLETION_TRIES:
        if tried == 0:
            for argument of action:
                using Arg = type(argument)
                if _is_missing(S, Arg, G):
                    from_byte_vector(argument, input, index)
        else:
            _ask_validators(validators, action, game, input, index)
        if action is ApplicableTo<G>:
            if can apply(action, game):
                return true
        tried = tried + 1
    return false

# Gives a value to each argument that a validator can produce.
fun<S, K, G> _ask_validators(S validators, K action, G game, Vector<Byte> input, Int index):
    for argument of action:
        using Arg = type(argument)
        if _is_missing(S, Arg, G):
            let count = 0
            _from_random_of(validators, argument, -1, count, input, index, game)
            if count != 0:
                let wanted = 0
                if count != 1:
                    wanted = parse_choice(count, input, index)
                count = 0
                let start = index
                _from_random_of(validators, argument, wanted, count, input, index, game)
                if index - start > max_byte_size_of(argument):
                    print("ERROR: from_random read "s + to_string(index - start) + " bytes for an argument that takes at most "s + to_string(max_byte_size_of(argument)) + ", in "s + to_string(action))
                    assert(false, "from_random read more bytes than its argument has")

# What `enumerate_partially` lists for the actions that can wait together. The ones
# with nothing to look for are apart, since `can apply` is enough for them.
cls<A> PartialChoices:
    Vector<A> complete
    Vector<A> incomplete
    # why some of the actions are in neither, as `get_enumeration_errors` says
    String errors
    Bool filled

# Lists the actions of the group that is at `wanted` in `groups`, which is a
# `ResumptionGameAction`.
fun<Groups, A, G, Any> fill_partial_choices(PartialChoices<A> choices, Groups groups, Int wanted, G game, Any any):
    choices.filled = true
    let current = 0
    for group of groups:
        if current == wanted:
            _fill_from_group(choices, group, game, any)
        current = current + 1

fun<Group, A, G, Any> _fill_from_group(PartialChoices<A> choices, Group group, G game, Any any):
    if _none_has_missing(Group, G, Any):
        append_group_actions(group, choices.complete)
        if is_surely_enumerable(Group):
            return
        choices.errors.append(get_enumeration_errors(group))
        return
    for kind of group:
        using Kind = type(kind)
        let action : Kind
        let choice : A
        choice = action
        let errors : String
        if _needs_kind_check(Kind, G, Any):
            errors = _errors_of(choice, game, any)
        if errors.size() != 0:
            choices.errors.append(errors)
        else:
            if _has_missing(Kind, G, Any):
                let values : Vector<Kind>
                enumerate_partially(action, game, any, values)
                for value in values:
                    choice = value
                    choices.incomplete.append(choice)
            else:
                for value in enumerate(action):
                    choice = value
                    choices.complete.append(choice)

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
fun<G, A, Any> _pick_from(PartialChoices<A> choices, G game, Any validators, Vector<Byte> input, Int position, A chosen) -> Bool:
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
    if _none_has_missing(A, G, Any):
        return false
    for kind of action:
        using Kind = type(kind)
        if action is Kind:
            if _has_missing(Kind, G, Any):
                return can_complete(action, game, validators)
    return false

fun<G, A, Any> _complete_any(A action, G game, Any validators, Vector<Byte> input, Int position) -> Bool:
    for kind of action:
        using Kind = type(kind)
        if action is Kind:
            if _has_missing(Kind, G, Any):
                return complete_action(action, game, validators, input, position)
    return false

# Picks legal actions of a game, listing as few of them as it can. `Groups` is a
# `ResumptionGameAction`, and `A` an `AnyGameAction`. The `any` of its functions is an
# `AnyGameValidators`.
cls<Groups, A> RandomActions:
    Vector<PartialChoices<A>> _choices
    # both list only the actions of the place where the game is waiting
    ActionGroupCache<Groups, A> _all

    # Returns what is listed for the place where the game waits, or -1 for its
    # position when it waits for nothing.
    fun<G, Any> _group_of(G game, Any any) -> Int:
        let groups : Groups
        let group = -1
        if groups is ResumptionGroups:
            group = resumption_group(groups, resume_index_of(game))
        if self._choices.size() == 0:
            self._choices.resize(count_action_groups(groups))
        if group != -1:
            if !self._choices[group].filled:
                fill_partial_choices(self._choices[group], groups, group, game, any)
        return group

    # Writes in `chosen` a legal action that the bytes pick. Each action counts once,
    # however many values has an argument that a validator produces. Returns false if
    # it finds none, which proves that there is none only when `misses_some` is false.
    fun<G, Any> pick(G game, Any any, Vector<Byte> random, Int index, A chosen) -> Bool:
        let group = self._group_of(game, any)
        if group == -1:
            return false
        return _pick_from(self._choices[group], game, any, random, index, chosen)

    # The same, but every value of every argument is listed, which can be slow.
    fun<G> pick_from_all(G game, Vector<Byte> random, Int index, A chosen) -> Bool:
        ref moves = self._all.get(resume_index_of(game))
        let legal = _legal_ones(moves, game)
        if legal.size() == 0:
            return false
        chosen = moves.get(legal.get(parse_choice(legal.size(), random, index)))
        return true

    # Whether `pick` can miss legal actions at this place of the game.
    fun<G, Any> misses_some(G game, Any any) -> Bool:
        let group = self._group_of(game, any)
        if group == -1:
            return false
        ref choices = self._choices[group]
        return choices.incomplete.size() != 0 or choices.errors.size() != 0

    # Why some actions of this place cannot be found, or an empty string.
    fun<G, Any> errors_at(G game, Any any) -> String:
        let group = self._group_of(game, any)
        let none : String
        if group == -1:
            return none
        return self._choices[group].errors

    # Appends to `out` the actions of this place that can be listed, legal or not, and
    # some legal ones of the others: those found by asking the validators
    # `SAMPLES_OF_ACTION` times. The same `number`, which
    # is not negative, gives the same ones.
    fun<G, Any> list_some(G game, Any any, Int number, Vector<A> out):
        let group = self._group_of(game, any)
        if group == -1:
            return
        ref choices = self._choices[group]
        for action in choices.complete:
            out.append(action)
        let random : Vector<Byte>
        let seed = number % 2147483647
        if seed == 0:
            seed = 1
        while random.size() != 4096:
            seed = (seed * 48271) % 2147483647
            random.append(byte(seed / 256))
        let index = 0
        for action in choices.incomplete:
            let first = out.size()
            let sample = 0
            while sample != SAMPLES_OF_ACTION and _can_complete_any(action, game, any):
                if index > random.size() / 2:
                    index = sample
                let found = action
                if _complete_any(found, game, any, random, index):
                    if !_is_in(out, first, found):
                        out.append(found)
                sample = sample + 1

# How many times `list_some` looks for the missing arguments of an action.
const SAMPLES_OF_ACTION = 32

fun<A> _is_in(Vector<A> all, Int first, A wanted) -> Bool:
    let i = first
    while i < all.size():
        if equal(all[i], wanted):
            return true
        i = i + 1
    return false

# Writes in `chosen` a legal action of a game, picked by random bytes. When the
# validators do not find any it lists all of them. Returns false if there is none.
fun<G, A, Groups, Any> random_action(G game, RandomActions<Groups, A> picker, Any any, Vector<Byte> random, A chosen) -> Bool:
    let index = 0
    if _none_has_missing(A, G, Any):
        # both ways list the same actions
        return picker.pick_from_all(game, random, index, chosen)
    if picker.pick(game, any, random, index, chosen):
        return true
    if !picker.misses_some(game, any):
        return false
    index = 0
    return picker.pick_from_all(game, random, index, chosen)

# The functions below are for a network that chooses the bytes one at a time.

# Returns, for each group of actions that can wait together, those that cannot be listed
# and that a validator can produce. They are what `enumerate_partially` returns.
fun<Groups, A, G, Any> actions_made_of_bytes(Groups groups, A variant, G game, Any any) -> Vector<Vector<A>>:
    let result : Vector<Vector<A>>
    result.resize(count_action_groups(groups))
    if _none_has_missing(A, G, Any):
        return result
    let i = 0
    for group of groups:
        for kind of group:
            using Kind = type(kind)
            let action : Kind
            if _has_missing(Kind, G, Any):
                if !can_enumerate(action):
                    let values : Vector<Kind>
                    enumerate_partially(action, game, any, values)
                    for value in values:
                        let choice : A
                        choice = value
                        result[i].append(choice)
        i = i + 1
    return result

# Returns the most bytes that `make_from_bytes` reads for this kind of action.
fun<A, G, Any> max_bytes_of_action(A action, G game, Any any) -> Int:
    if _none_has_missing(A, G, Any):
        return 0
    let total = 0
    for kind of action:
        using Kind = type(kind)
        if action is Kind:
            for candidate of any:
                using Candidate = type(candidate)
                if action is ValidatedBy<Candidate, G>:
                    for argument of action:
                        using Arg = type(argument)
                        if _is_missing(Candidate, Arg, G):
                            # one more to pick a validator, when many produce it
                            total = total + max_byte_size_of(argument) + 1
    return total

# Whether `make_from_bytes` has a validator to ask in this state of the game.
fun<A, G, Any> can_make_from_bytes(A action, G game, Any any) -> Bool:
    return _can_complete_any(action, game, any)

# Asks the validators, once, for the arguments that `enumerate_partially` left out, and
# returns how many bytes they read. The action can be illegal.
fun<A, G, Any> make_from_bytes(A action, G game, Any any, Vector<Byte> input) -> Int:
    if _none_has_missing(A, G, Any):
        return 0
    let index = 0
    for kind of action:
        using Kind = type(kind)
        if action is Kind:
            if _has_missing(Kind, G, Any):
                for candidate of any:
                    using Candidate = type(candidate)
                    if action is ValidatedBy<Candidate, G>:
                        _ask_validators(validators_of(action, game), action, game, input, index)
    return index
