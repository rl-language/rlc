# The fuzz mode `ui`. It clicks on what the interface of a game shows, and finds what
# is wrong with the interface as well as with the game.

import action
import enumeration
import algorithms.equal
import algorithms.hash
import entry.fuzzing
import string
import serialization.print
import collections.vector
import ui.play

# Clicks where the bytes of `input` say. The program stops at the first problem. The
# clicks it prints can be given to `play_ui`, to see the screen where that happened.
fun<Playable G, A, Groups> fuzz_ui(G game, A any, Groups groups, Vector<Byte> input, Int printed):
    let fuzzer : Fuzzer<G, A, Groups>
    fuzzer.input = input
    fuzzer.printed = printed
    fuzzer.can_list = get_enumeration_errors(any).size() == 0
    if printed == PRINT_CLICKS:
        fuzzer.numbered = every_action(any)
    let current = game
    check_game(current)
    while fuzzer.position < input.size():
        if current.is_done():
            return
        fuzzer.step(current)
        check_game(current)

# Plays a game through its interface. A line that starts with # tells what is
# wrong.
#
# On the turn of a player it finds the legal actions that no click plays, and when
# there is nothing to click at all. It also finds functions of the interface that
# change the game.
cls<G, A, Groups> Fuzzer:
    Vector<Byte> input
    Int position
    Int printed
    Screen<A> screen
    # whether the actions can be listed
    Bool can_list
    # the actions of each place where the game waits
    ActionGroupCache<Groups, A> candidates
    # all the actions, with the numbers that `play_ui` gives them
    Vector<A> numbered

    # Prints a command of `play_ui`, when clicks are printed.
    fun say(String command):
        if self.printed == PRINT_CLICKS:
            print(command)

    # Prints the command that plays an action, when clicks are printed.
    fun say_move(A action):
        let i = 0
        while i < self.numbered.size():
            if equal(self.numbered.get(i), action):
                self.say("move "s + to_string(i))
                return
            i = i + 1

    # Prints an action, when actions are printed.
    fun say_action(A action):
        if self.printed == PRINT_ACTIONS:
            print(action)

    # Prints a problem and stops the program, which is how libFuzzer learns of it.
    fun report(String problem):
        print("# "s + problem)
        assert(false, "the interface has a problem")

    # Plays one step.
    fun step(G game):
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

        let clicks : Vector<Int>
        let i = 0
        while i < self.screen.targets.size():
            if self.screen.targets.get(i).legal:
                clicks.append(i)
            i = i + 1
        let legal : Vector<Int>
        # -1 is waited on by nothing, so it has no actions
        let place = -1
        if self.can_list:
            place = resume_index_of(game)
        ref moves = self.candidates.get(place)
        let valid = make_valid_actions_vector(moves, game)
        get_valid_actions(valid, moves, game)
        i = 0
        while i < moves.size():
            if valid.get(i) == byte(1):
                legal.append(i)
            i = i + 1

        if player != -1:
            for position in actions_without_click(self.screen, game, moves):
                self.report("nothing to click for "s + action_text(moves.get(position)))
            if clicks.size() == 0:
                self.report("player "s + to_string(player) + " has nothing to click"s)
        if clicks.size() + legal.size() == 0:
            self.report("nothing can be done, but the game is not over"s)

        let clicks_now = clicks.size() != 0 and player != -1
        if legal.size() != 0 and clicks_now:
            clicks_now = parse_choice(3, self.input, self.position) != 0
        if clicks_now or legal.size() == 0:
            let chosen = clicks.get(parse_choice(clicks.size(), self.input, self.position))
            self.say("click "s + to_string(chosen))
            if self.screen.targets.get(chosen).plays():
                self.say_action(self.screen.targets.get(chosen).action)
            click_target(self.screen, game, chosen)
        else:
            let chosen = legal.get(parse_choice(legal.size(), self.input, self.position))
            self.say_move(moves.get(chosen))
            self.say_action(moves.get(chosen))
            play_action(moves.get(chosen), game)
