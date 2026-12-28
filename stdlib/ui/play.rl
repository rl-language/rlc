# Plays a game through its interface without a window: what is on the screen, what
# can be done, and what a click does. The files `show`, `play_ui` and `fuzz_ui` of
# the folder `entry` use it.

import action
import algorithms.equal
import algorithms.hash
import enumeration
import string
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

# Whether an action is legal now.
fun<G, A> can_play(A action, G game) -> Bool:
    if action is ApplicableTo<G>:
        return can apply(action, game)
    return false

# Plays an action.
fun<G, A> play_action(A action, G game):
    if action is ApplicableTo<G>:
        apply(action, game)

# Whether one of the targets of a screen plays an action.
fun<A> is_offered(Screen<A> screen, A action) -> Bool:
    for target in screen.targets:
        if target.plays():
            if equal(target.action, action):
                return true
    return false

# Removes the actions that a click on the screen plays.
fun<A> remove_offered(Screen<A> screen, Vector<A> moves, Vector<Int> positions):
    let i = 0
    while i < positions.size():
        if is_offered(screen, moves.get(positions.get(i))):
            positions.erase(i)
        else:
            i = i + 1

# Returns the positions in `actions` of those that are legal and that no click
# plays, whatever is selected. It tries each selection that a click can make.
fun<G, A> actions_without_click(Screen<A> screen, G game, Vector<A> moves) -> Vector<Int>:
    let positions : Vector<Int>
    let i = 0
    while i < moves.size():
        if can_play(moves.get(i), game):
            positions.append(i)
        i = i + 1
    remove_offered(screen, moves, positions)
    let j = 0
    while j < screen.targets.size() and positions.size() != 0:
        ref target = screen.targets.get(j)
        if target.selects.size() != 0:
            let other : Screen<A>
            other.viewer = screen.viewer
            other.silent = true
            other.select(target.selects, target.value)
            show_game(other, game)
            remove_offered(other, moves, positions)
        j = j + 1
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
fun<G, A> legal_actions_text(G game, Vector<A> moves) -> String:
    let text = "chance plays one of these:\n"s
    let i = 0
    while i < moves.size():
        if can_play(moves.get(i), game):
            text.append("  move "s + to_string(i) + ": "s + action_text(moves.get(i)) + "\n"s)
        i = i + 1
    return text

# Returns the text of the screen, with the legal actions that no click plays.
fun<G, A> screen_text(Screen<A> screen, G game, Vector<A> moves) -> String:
    let before = compute_hash_of(game)
    show_game(screen, game)
    let text = screen.text
    if compute_hash_of(game) != before:
        text.append("problem: a function of the interface changes the game\n")
    if screen.is_over:
        text.append("the game is over\n")
        return text
    if player_of(game) == -1:
        text.append(legal_actions_text(game, moves))
        return text
    let missing = actions_without_click(screen, game, moves)
    if missing.size() != 0:
        text.append("legal, but nothing to click:\n")
        for position in missing:
            text.append("  move "s + to_string(position) + ": "s + action_text(moves.get(position)) + "\n"s)
    return text

# Does what a click on a target does.
fun<G, A> click_target(Screen<A> screen, G game, Int position):
    let target = screen.targets.get(position)
    if target.selects.size() != 0:
        screen.click_selection(target)
    else:
        play_action(target.action, game)
