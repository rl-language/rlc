# Plays a game through its interface without a window: what is on the screen, what
# can be done, and a player that tries things at random. `ui/screen_entry.rl` uses
# it.

import action
import algorithms.equal
import algorithms.hash
import enumeration
import rng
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

# What a target was during a game, to find those that were never legal.
cls SeenTarget:
    String rule
    String makes
    Bool legal

# Plays at random for some steps, and prints each as a command of `play_ui` before
# doing it. Lines that start with # tell what is wrong. `start` is a new game.
#
# On the turn of a player it finds the legal actions that no click plays, and when
# there is nothing to click at all. It also finds functions of the interface that
# change the game.
cls<G, A> Fuzzer:
    RNG random
    Screen<A> screen
    Vector<A> moves
    Vector<SeenTarget> seen
    Vector<String> problems

    # Prints a problem, once.
    fun report(String problem):
        for known in self.problems:
            if known == problem:
                return
        self.problems.append(problem)
        print("# "s + problem)

    # Remembers which targets were there, and which were legal.
    fun remember_targets():
        for target in self.screen.targets:
            let found = false
            for old in self.seen:
                if old.rule == target.rule and old.makes == target.makes:
                    found = true
                    old.legal = old.legal or target.legal
            if !found:
                let made : SeenTarget
                made.rule = target.rule
                made.makes = target.makes
                made.legal = target.legal
                self.seen.append(made)

    # Plays one step. Returns false when nothing can be done.
    fun step(G game) -> Bool:
        let player = player_of(game)
        let viewer = max(player, -1)
        if self.screen.viewer != viewer:
            self.screen.viewer = viewer
            self.screen.selections.clear()
            print("player "s + to_string(viewer))
        let before = compute_hash_of(game)
        self.screen.silent = true
        show_game(self.screen, game)
        if compute_hash_of(game) != before:
            self.report("a function of the interface changes the game"s)
        self.remember_targets()

        let clicks : Vector<Int>
        let i = 0
        while i < self.screen.targets.size():
            if self.screen.targets.get(i).legal:
                clicks.append(i)
            i = i + 1
        let legal : Vector<Int>
        i = 0
        while i < self.moves.size():
            if can_play(self.moves.get(i), game):
                legal.append(i)
            i = i + 1

        if player != -1:
            for position in actions_without_click(self.screen, game, self.moves):
                self.report("nothing to click for "s + action_text(self.moves.get(position)))
            if clicks.size() == 0:
                self.report("player "s + to_string(player) + " has nothing to click"s)
        if clicks.size() + legal.size() == 0:
            self.report("nothing can be done, but the game is not over"s)
            return false

        let clicks_now = clicks.size() != 0 and player != -1
        if legal.size() != 0 and clicks_now:
            clicks_now = self.random.randint(0, 3) != 0
        if clicks_now or legal.size() == 0:
            let chosen = clicks.get(self.random.randint(0, clicks.size()))
            print("click "s + to_string(chosen))
            click_target(self.screen, game, chosen)
        else:
            let chosen = legal.get(self.random.randint(0, legal.size()))
            print("move "s + to_string(chosen))
            play_action(self.moves.get(chosen), game)
        return true

    # Prints what to look at after playing. Returns how many problems there were.
    fun finish(Int steps) -> Int:
        for target in self.seen:
            if !target.legal:
                print("# never legal in this run: "s + target.makes + " of "s + target.rule)
        print("# "s + to_string(steps) + " steps, "s + to_string(self.problems.size()) + " problems"s)
        return self.problems.size()
