# What a click does now, for `ui.show`. `ui.clicks` writes the code that finds it
# in the generated interfaces.

import action
import string
import collections.vector
import ui.clicks
import ui.screen
import ui.ui_value
import ui.values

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
fun<T> take_numbers(T argument, ActionNumbers numbers, Int position) -> Bool:
    if is_single_number(argument):
        if position >= numbers.size():
            return false
        let number = numbers.get(position)
        position = position + 1
        if argument is Bool:
            argument = number != 0
            return true
        let bounds = value_bounds(argument)
        if bounds.bounded:
            if number < bounds.low or number >= bounds.high:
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

# Reads the numbers in the fields of an argument, in the same order.
fun<T> read_numbers(T argument, ActionNumbers numbers):
    if argument is Int:
        numbers.append(argument)
    else if argument is Bool:
        numbers.append(int(argument))
    else if argument is Enum:
        numbers.append(argument.as_int())
    else if is_single_number(argument):
        numbers.append(number_in(argument))
    else if is_open(T):
        for field of argument:
            read_numbers(field, numbers)

# Makes a target play an action, if it is legal.
fun<G, A, M> play_with(Screen<A> screen, G game, ClickTarget<A> target, M move):
    if move is ApplicableTo<G>:
        if !screen.is_over:
            target.legal = can apply(move, game)
        if target.legal or screen.described:
            store_action(target.action, move)

# Adds a target to the current widget, unless only the legal ones are wanted and it is
# not.
fun<A> add_target(Screen<A> screen, ClickTarget<A> target, String effect):
    if screen.only_legal and !target.legal:
        return
    target.box = screen.boxes.current
    screen.targets.append(target)
    if screen.described:
        screen.effects.append(effect)
        screen.target_rules.append(""s)

# Adds what a click does that gives the values in `event` to `action`.
fun<G, A, M, E> add_target_of(Screen<A> screen, G game, M action, E event, Int button):
    if screen.can_skip(action):
        return
    let given : GivenNumbers
    for value of event:
        if value is UIValue:
            screen.reads_selection = false
            given.append(value_now(screen, game, value))
            if screen.reads_selection:
                if value is NamesSelection:
                    given.add_selection(selected_name(value))
                else:
                    given.depends = true
    add_after_selecting(screen, game, action, given, screen.boxes.current, button)
    add_click(screen, game, action, given, button)

# The numbers that a rule gives to an action, and what they depend on.
cls GivenNumbers:
    ActionNumbers numbers
    # those that are what is selected, and those that can be any
    Bool[MAX_NUMBERS] are_selected
    Bool[MAX_NUMBERS] can_be_any
    # whether some of them is not known
    Bool unknown
    # the name of what is selected, if some depends on it
    Bool is_selected
    StringLiteral selection
    # whether something else than the numbers depends on what is selected
    Bool depends

    fun append(GivenNumber given):
        self.unknown = self.unknown or !given.known
        if given.own:
            self.can_be_any[self.numbers.count] = true
        self.numbers.append(given.number)

    # Says that the last number is what is selected under a name.
    fun add_selection(StringLiteral name):
        self.are_selected[self.numbers.count - 1] = true
        if self.is_selected and !same_text(self.selection, name):
            self.depends = true
        self.is_selected = true
        self.selection = name

# Keeps what a click could play after something else is selected.
# `box` is as in `ClickAfterSelecting`.
fun<G, A, M> add_after_selecting(Screen<A> screen, G game, M action, GivenNumbers given, Int box, Int button):
    if !screen.finds_after_selecting:
        return
    if given.depends or (given.is_selected and (action is SelectsValue or action is FunctionAction)):
        screen.depends_on_selection = true
    else if given.is_selected:
        let made : ClickAfterSelecting
        made.box = box
        made.button = button
        made.makes = type_name(M)
        made.numbers = given.numbers
        made.are_selected = given.are_selected
        made.can_be_any = given.can_be_any
        made.selection = given.selection
        screen.after_selecting.append(made)

# Adds what a click does that gives some numbers to `action`.
fun<G, A, M> add_click(Screen<A> screen, G game, M action, GivenNumbers given, Int button):
    let target : ClickTarget<A>
    target.button = button
    target.makes = type_name(M)
    let effect : String
    if screen.described:
        effect = s(target.makes)
    if action is SelectsValue:
        if !given.unknown and given.numbers.size() == 1:
            target.is_select = true
            target.selects = selection_name(action)
            target.value = given.numbers.get(0)
            target.legal = !screen.is_over or button == 0
            if screen.described:
                effect = "select "s + s(target.selects) + " "s + to_string(target.value)
    else if action is FunctionAction:
        if !given.unknown:
            effect = returned_action(screen, game, action, given.numbers, target, effect)
    else if action is ApplicableTo<G>:
        let move = action
        if !given.unknown:
            if take_all_numbers(move, given.numbers):
                play_with(screen, game, target, move)
                if screen.described:
                    effect = action_text(move)
    add_target(screen, target, effect)

# Writes numbers in the fields of an action. Returns whether it can have them, and no
# more.
fun<M> take_all_numbers(M move, ActionNumbers numbers) -> Bool:
    let position = 0
    for field of move:
        if !take_numbers(field, numbers, position):
            return false
    return position == numbers.size()
