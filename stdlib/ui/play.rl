# Plays a game through its interface without a window: what is on the screen, what
# can be done, and what a click does. The files `show`, `play_ui` and `fuzz_ui` of
# the folder `entry` use it.

import action
import algorithms.equal
import algorithms.hash
import enumeration
import string
import random_action
import serialization.print
import collections.vector
import ui.show

# Returns the actions of a game with all of their arguments, or none when they are
# too many to list, as with an argument that is an `Int`.
fun<A> every_action(A any) -> Vector<A>:
    let moves : Vector<A>
    if get_enumeration_errors(any).size() == 0:
        moves = enumerate(any)
    return moves

# The actions that a game can be asked about. The place of an action in `all` is its
# number.
cls<A> KnownActions:
    Vector<A> all
    # whether `all` is only for the place where the game waits
    Bool is_partial
    # why the others cannot be listed, and whether there may be others
    String errors
    Bool misses_some

# Returns the actions of a game with all of their arguments. When they are too many to
# list, as with an argument that is an `Int`, it returns those of the place where the game
# waits: all of the ones that can be listed, and some of the others, if a validator
# has `from_random` for them.
fun<G, A, Groups, Any> known_actions(G game, A any, Groups groups, Any validators) -> KnownActions<A>:
    let known : KnownActions<A>
    if get_enumeration_errors(any).size() == 0:
        known.all = enumerate(any)
        return known
    let picker : RandomActions<Groups, A>
    find_actions(known, picker, game, validators)
    return known

# Changes `known` to the actions of the place where the game waits. `picker` can be kept for
# the next time, so that it does not list the same actions again.
fun<G, A, Groups, Any> find_actions(KnownActions<A> known, RandomActions<Groups, A> picker, G game, Any validators):
    known.all.clear()
    known.is_partial = true
    # another state gives other samples, and the same state always the same
    picker.list_some(game, validators, compute_hash_of(game), known.all)
    known.errors = picker.errors_at(game, validators)
    known.misses_some = picker.misses_some(game, validators)

# Whether an action is legal now.
fun<G, A> can_play(A action, G game) -> Bool:
    if action is ApplicableTo<G>:
        return can apply(action, game)
    return false

# Plays an action.
fun<G, A> play_action(A action, G game):
    if action is ApplicableTo<G>:
        apply(action, game)

# The positions of the targets that a player can click.
fun<A> clickable_targets(Screen<A> screen) -> Vector<Int>:
    let positions : Vector<Int>
    let i = 0
    while i < screen.targets.size():
        if screen.can_be_clicked(i):
            positions.append(i)
        i = i + 1
    return positions

# Whether one of some targets plays an action.
fun<A> is_offered(Screen<A> screen, Vector<Int> clickable, A action) -> Bool:
    for i in clickable:
        ref target = screen.targets.get(i)
        if !target.is_select:
            if equal(target.action, action):
                return true
    return false

# Whether a click on some target selects a value.
fun<A> can_select(Screen<A> screen, Vector<Int> clickable, StringLiteral name, Int value) -> Bool:
    for i in clickable:
        ref target = screen.targets.get(i)
        if target.is_select and target.value == value:
            if same_text(target.selects, name):
                return true
    return false

# Whether an action is played by a click after another one that selects something, as
# when a player selects a unit and then the square where it goes.
fun<A> is_offered_after_selecting(Screen<A> screen, Vector<Int> clickable, A action) -> Bool:
    for field of action:
        using Type = type(field)
        if action is Type:
            let numbers : ActionNumbers
            for argument of action:
                read_numbers(argument, numbers)
            for click in screen.after_selecting:
                if same_text(click.makes, type_name(Type)) and matches(screen, clickable, click, numbers):
                    return true
            return false
    return false

fun<A> matches(Screen<A> screen, Vector<Int> clickable, ClickAfterSelecting click, ActionNumbers numbers) -> Bool:
    if click.numbers.size() != numbers.size():
        return false
    let position = -1
    let i = 0
    while i < numbers.size():
        if click.are_selected[i]:
            if position != -1:
                if numbers.get(i) != numbers.get(position):
                    return false
            position = i
        else if !click.can_be_any[i] and click.numbers.get(i) != numbers.get(i):
            return false
        i = i + 1
    if click.box != -1:
        if !screen.is_reachable(click.box, click.button, screen.first_target_of(click.box + 1)):
            return false
    return can_select(screen, clickable, click.selection, numbers.get(position))

# An action that an interface can leave without a click on purpose, as one that is only
# for programs. The interface defines the function:
#
#     fun needs_no_click(AnyGameAction action) -> Bool:
#         return action is GameSkipToEnd
#
# The game can leave an automated action off the screen. The rule only affects the coverage check.
#
# | Before | After |
# | --- | --- |
# | ![SaysWhatNeedsNoClick before](../../imgs/ui/reference/SaysWhatNeedsNoClick_before.png) | ![SaysWhatNeedsNoClick after](../../imgs/ui/reference/SaysWhatNeedsNoClick_after.png) |
trait<A> SaysWhatNeedsNoClick:
    fun needs_no_click(A action) -> Bool

# Whether the interface leaves an action without a click on purpose.
fun<A> is_left_out(A action) -> Bool:
    if action is SaysWhatNeedsNoClick:
        return needs_no_click(action)
    return false

# Returns the positions in `moves` of the legal actions that no click plays, whatever is
# selected, without those that need none. `legal` are the positions of those that are legal. The screen must have been
# shown with `finds_after_selecting`.
fun<G, A> actions_without_click(Screen<A> screen, G game, Vector<A> moves, Vector<Int> legal) -> Vector<Int>:
    let missing : Vector<Int>
    let clickable = clickable_targets(screen)
    for position in legal:
        if !is_offered(screen, clickable, moves.get(position)):
            if !is_offered_after_selecting(screen, clickable, moves.get(position)):
                if !is_left_out(moves.get(position)):
                    missing.append(position)
    if missing.size() != 0 and screen.depends_on_selection:
        remove_offered_later(screen, game, moves, clickable, missing)
    return missing

# Removes the actions that a click plays after one that selects something, by showing the
# game again with each thing that can be selected. This is only needed when more than the
# arguments of the clicks depends on what is selected.
fun<G, A> remove_offered_later(Screen<A> screen, G game, Vector<A> moves, Vector<Int> clickable, Vector<Int> missing):
    for position in clickable:
        ref target = screen.targets.get(position)
        if target.is_select and missing.size() != 0:
            let other : Screen<A>
            other.viewer = screen.viewer
            other.only_legal = true
            other.waited = screen.waited
            other.select(target.selects, target.value)
            show_game(other, game)
            let others = clickable_targets(other)
            let i = 0
            while i < missing.size():
                if is_offered(other, others, moves.get(missing.get(i))):
                    missing.erase(i)
                else:
                    i = i + 1

# The positions in `moves` of the actions that are legal.
fun<G, A> legal_positions(Vector<A> moves, G game) -> Vector<Int>:
    let positions : Vector<Int>
    let i = 0
    while i < moves.size():
        if can_play(moves.get(i), game):
            positions.append(i)
        i = i + 1
    return positions

# The number of the action of a player, or -1 for chance.
fun<G> player_of(G game) -> Int:
    let player = 0
    if game is HasPlayers:
        player = get_current_player(game)
    return player

# A game that says whose turn it is. Without it there is only the player 0.
trait<G> HasPlayers:
    fun get_current_player(G game) -> Int

# Returns the legal actions on the turn of chance, which nobody clicks.
fun<G, A> legal_actions_text(G game, KnownActions<A> known) -> String:
    ref moves = known.all
    let text = "chance plays one of these"s + others_text(known) + ":\n"s
    let i = 0
    while i < moves.size():
        if can_play(moves.get(i), game):
            text.append("  move "s + to_string(i) + ": "s + action_text(moves.get(i)) + "\n"s)
        i = i + 1
    return text

# Returns what is said of a list of actions when there may be others.
fun<A> others_text(KnownActions<A> known) -> String:
    if known.misses_some:
        return " (there may be others)"s
    return ""s

# Returns the text of the screen, with the legal actions that no click plays.
fun<G, A> screen_text(Screen<A> screen, G game, KnownActions<A> known) -> String:
    ref moves = known.all
    let before = compute_hash_of(game)
    screen.described = true
    screen.finds_after_selecting = true
    show_game(screen, game)
    let text = screen.text()
    if compute_hash_of(game) != before:
        text.append("problem: a function of the interface changes the game\n")
    if screen.is_over:
        text.append("the game is over\n")
        return text
    text.append(known.errors)
    if player_of(game) == -1:
        text.append(legal_actions_text(game, known))
        return text
    let missing = actions_without_click(screen, game, moves, legal_positions(moves, game))
    if missing.size() != 0:
        text.append("legal, but nothing to click"s + others_text(known) + ":\n"s)
        for position in missing:
            text.append("  move "s + to_string(position) + ": "s + action_text(moves.get(position)) + "\n"s)
    return text

# Does what a click on a target does.
fun<G, A> click_target(Screen<A> screen, G game, Int position):
    let target = screen.targets.get(position)
    if target.is_select:
        screen.click_selection(target)
    else:
        play_action(target.action, game)
