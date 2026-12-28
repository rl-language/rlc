# What a click does now, for `ui.show`. `ui.clicks` writes the code that finds it
# in the generated interfaces.

import action
import string
import collections.vector
import ui.clicks
import ui.screen
import ui.ui_value

# "Begin move" for GameBeginMove, an action of Game
fun action_title(StringLiteral action, StringLiteral game) -> String:
    let text = s(action)
    let title = ""s
    let i = s(game).size()
    while i < text.size():
        let c = text.get(i)
        if title.size() != 0 and c >= 'A' and c <= 'Z':
            title.append(' ')
            title.append(c + byte(32))
        else:
            title.append(c)
        i = i + 1
    return title

# The text of an action, as `GameMark {x: 1, y: 0}`.
fun<M> action_text(M move) -> String:
    if move is Alternative:
        for field of move:
            using Type = type(field)
            if move is Type:
                return action_text(move)
        return ""s
    let text = s(type_name(M))
    let fields = to_string(move)
    if fields.size() != 0 and !(fields == text):
        text.append(" ")
        text.append(fields)
    return text

# Copies an action in a value that holds any action of the game.
fun<A, M> store_action(A any, M move):
    if move is A:
        any = move
    else if move is Alternative:
        for field of move:
            using Type = type(field)
            if move is Type:
                store_action(any, move)
                return
    else:
        any = move

# Writes numbers in the fields of an argument, in order, starting from the one at
# `position`. Returns whether the argument can have them.
fun<T> take_numbers(T argument, Vector<Int> numbers, Int position) -> Bool:
    if is_single_number(argument):
        if position >= numbers.size():
            return false
        let number = numbers.get(position)
        position = position + 1
        if argument is Bool:
            argument = number != 0
            return true
        let range = value_range(argument)
        if range.bounded:
            if number < range.low or number >= range.high:
                return false
        if argument is Int:
            argument = number
        else if argument is Enum:
            argument.from_int(number)
        else:
            for field of argument:
                if field is Int:
                    field = number
        return true
    if is_open(T):
        for field of argument:
            if !take_numbers(field, numbers, position):
                return false
        return true
    return false

# Makes a target play an action, if it is legal.
fun<G, A, M> play_with(Screen<A> screen, G game, ClickTarget<A> target, M move):
    if move is ApplicableTo<G>:
        if !screen.silent:
            target.effect = action_text(move)
        if !screen.is_over:
            target.legal = can apply(move, game)
        store_action(target.action, move)

# Returns what a click does that gives some numbers to `action`.
fun<G, A, M> target_with(Screen<A> screen, G game, M action, Vector<GivenNumber> given, Int button) -> ClickTarget<A>:
    let target : ClickTarget<A>
    target.button = button
    target.makes = s(type_name(M))
    target.effect = target.makes
    let numbers : Vector<Int>
    for number in given:
        if !number.known:
            return target
        numbers.append(number.number)
    if action is SelectsValue:
        if numbers.size() == 1:
            target.selects = s(selection_name(action))
            target.value = numbers.get(0)
            target.legal = !screen.is_over or button == 0
            target.effect = "select "s + target.selects + " "s + to_string(target.value)
    else if action is FunctionAction:
        returned_action(screen, game, action, numbers, target)
    else if action is ApplicableTo<G>:
        let move = action
        let position = 0
        for field of move:
            if !take_numbers(field, numbers, position):
                return target
        if position == numbers.size():
            play_with(screen, game, target, move)
    return target

# Returns what a click does that gives the values in `event` to `action`.
fun<G, A, M, E> target_of(Screen<A> screen, G game, M action, E event, Int button) -> ClickTarget<A>:
    let given : Vector<GivenNumber>
    for value of event:
        if value is UIValue:
            given.append(value_now(screen, game, value))
    return target_with(screen, game, action, given, button)
