# `rlc GAME.rl --interpret=play_ui` plays a game through its interface, as text. It
# prints the screen, and then reads one of these commands:
#
# - `click 3` clicks the target 3
# - `move 12` plays an action that is listed below the screen, since nothing on the
#   screen plays it
# - `player 1` shows the screen of player 1, and `player -1` what everyone sees
# - `quit` stops

import action
import collections.vector
import string
import serialization.print
import ui.interface
import ui.play

# Plays until the game is over, or there are no more commands. Returns 1 when one of
# the commands could not be done.
fun<G, A, Groups, Any> play_ui(G game, A any, Groups groups, Any validators) -> Int:
    check_interface(game)
    let session : UISession<A>
    session.known = known_actions(game, any, groups, validators)
    session.viewer = -1
    let result = 0
    let line : String
    print(session.look(game))
    while !session.is_over and read_line(line):
        if line == "quit"s:
            return result
        if line.size() != 0:
            if session.command(game, line):
                if session.known.is_partial:
                    session.known = known_actions(game, any, groups, validators)
                print(session.look(game))
            else:
                print("cannot do this now: "s + line)
                result = 1
    return result

# Who is looking at a game, and what is selected.
cls<A> UISession:
    Int viewer
    Vector<Selection> selections
    KnownActions<A> known
    Bool is_over

    # Returns the screen and what can be done.
    fun<G> look(G game) -> String:
        let screen : Screen<A>
        screen.viewer = self.viewer
        screen.selections = self.selections
        let text = screen_text(screen, game, self.known)
        self.is_over = screen.is_over
        return text

    # Does what a command says. Returns false when it cannot be done.
    fun<G> command(G game, String line) -> Bool:
        let number = 0
        if reads_command(line, "click "s, number):
            return self.click(game, number)
        if reads_command(line, "move "s, number):
            return self.move(game, number)
        if reads_command(line, "player "s, number) and number >= -2:
            self.viewer = number
            self.selections.clear()
            return true
        return false

    # Clicks a target, which changes the game or what is selected.
    fun<G> click(G game, Int target) -> Bool:
        let screen : Screen<A>
        screen.viewer = self.viewer
        screen.selections = self.selections
        show_game(screen, game)
        if target < 0 or target >= screen.targets.size():
            return false
        if !screen.can_be_clicked(target):
            return false
        click_target(screen, game, target)
        self.selections = screen.selections
        return true

    # Plays an action, by its number.
    fun<G> move(G game, Int number) -> Bool:
        if number < 0 or number >= self.known.all.size():
            return false
        if !can_play(self.known.all.get(number), game):
            return false
        play_action(self.known.all.get(number), game)
        return true

# Whether a line is a command followed by a number, which is written in `number`.
fun reads_command(String line, String name, Int number) -> Bool:
    let i = 0
    while i < name.size():
        if i >= line.size():
            return false
        if line.get(i) != name.get(i):
            return false
        i = i + 1
    return parse_string(number, line, i) and i == line.size()
