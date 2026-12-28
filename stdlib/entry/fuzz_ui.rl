# The fuzz mode `ui`. It clicks on what the interface of a game shows, and finds what
# is wrong with the interface as well as with the game.

import action
import algorithms.equal
import algorithms.hash
import entry.choices
import string
import serialization.print
import collections.vector
import ui.play

# Clicks where `choices` says. Without an input it starts again when a game ends, and
# returns 1 when there are problems. The clicks it prints can be given to `play_ui`, up
# to the end of the first game.
fun<Playable G, A> fuzz_ui(G game, A any, Choices choices) -> Int:
    let fuzzer : Fuzzer<G, A>
    fuzzer.choices = choices
    fuzzer.moves = every_action(any)
    let current = game
    check_game(current)
    while fuzzer.choices.next():
        if current.is_done():
            if choices.has_input():
                return 0
            choices.remark("the game is over, this is a new one"s)
            current = game
        if !fuzzer.step(current):
            current = game
        check_game(current)
        fuzzer.steps = fuzzer.steps + 1
    if choices.has_input():
        return 0
    return int(fuzzer.finish() != 0)

# What a target was during a game, to find those that were never legal.
cls SeenTarget:
    String rule
    String makes
    Bool legal

# Plays a game through its interface. Lines that start with # tell what is
# wrong.
#
# On the turn of a player it finds the legal actions that no click plays, and when
# there is nothing to click at all. It also finds functions of the interface that
# change the game.
cls<G, A> Fuzzer:
    Choices choices
    Screen<A> screen
    Vector<A> moves
    Vector<SeenTarget> seen
    Vector<String> problems
    Int steps

    # Prints a command of `play_ui`, when clicks are printed.
    fun say(String command):
        if self.choices.prints_clicks():
            print(command)

    # Prints an action, when actions are printed.
    fun say_action(A action):
        if self.choices.prints_actions():
            print(action)

    # Prints a problem, once. With an input it stops the program, which is how
    # libFuzzer learns of it.
    fun report(String problem):
        if self.choices.has_input():
            print("# "s + problem)
            assert(false, "the interface has a problem")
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
            self.say("player "s + to_string(viewer))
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
            clicks_now = self.choices.choose(3) != 0
        if clicks_now or legal.size() == 0:
            let chosen = clicks.get(self.choices.choose(clicks.size()))
            self.say("click "s + to_string(chosen))
            if self.screen.targets.get(chosen).plays():
                self.say_action(self.screen.targets.get(chosen).action)
            click_target(self.screen, game, chosen)
        else:
            let chosen = legal.get(self.choices.choose(legal.size()))
            self.say("move "s + to_string(chosen))
            self.say_action(self.moves.get(chosen))
            play_action(self.moves.get(chosen), game)
        return true

    # Prints what to look at after playing. Returns how many problems there were.
    fun finish() -> Int:
        for target in self.seen:
            if !target.legal:
                print("# never legal in this run: "s + target.makes + " of "s + target.rule)
        print("# "s + to_string(self.steps) + " steps, "s + to_string(self.problems.size()) + " problems"s)
        return self.problems.size()
