# The interface of a game as text, for the command line. It is added next to a game
# that declares `play` and has `@classes`:
#
# - `--interpret=show_ui` prints the first screen
# - `--interact=play_ui` plays the game from the keyboard
# - `--interpret=fuzz_ui` plays at random, and prints what is wrong

import ui.play

# Prints the first screen, as somebody who only sees what everyone knows.
fun show_ui() -> String:
    let game = play()
    let any : AnyGameAction
    let screen : Screen<AnyGameAction>
    return screen_text(screen, game, every_action(any))

# Plays the game from the keyboard. It prints the screen, and then waits for one of
# these:
#
# - `click 3` clicks the target 3
# - `move 12` plays an action that is listed below the screen, since nothing on the
#   screen plays it
# - `player 1` shows the screen of player 1, and `player -1` what everyone sees
act play_ui() -> UISession:
    frm game = play()
    frm viewer = -1
    frm selections : Vector<Selection>
    print(session_text(game, viewer, selections))
    while !game.is_done():
        actions:
            act click(Int target) { can_click(game, viewer, selections, target) }
                click_in_session(game, viewer, selections, target)
            act move(Int number) { can_move(game, number) }
                move_in_session(game, number)
            act player(Int number) { number >= -2 }
                viewer = number
                selections.clear()
        print(session_text(game, viewer, selections))

# Returns the screen of a session, without its text.
fun session_screen(Game game, Int viewer, Vector<Selection> selections) -> Screen<AnyGameAction>:
    let screen : Screen<AnyGameAction>
    screen.viewer = viewer
    screen.selections = selections
    show_game(screen, game)
    return screen

# Returns what a session prints.
fun session_text(Game game, Int viewer, Vector<Selection> selections) -> String:
    let any : AnyGameAction
    let screen : Screen<AnyGameAction>
    screen.viewer = viewer
    screen.selections = selections
    return screen_text(screen, game, every_action(any))

# Whether a target is on the screen, and can be clicked.
fun can_click(Game game, Int viewer, Vector<Selection> selections, Int target) -> Bool:
    let screen = session_screen(game, viewer, selections)
    if target < 0 or target >= screen.targets.size():
        return false
    return screen.targets.get(target).legal

# Clicks a target, which changes the game or what is selected.
fun click_in_session(Game game, Int viewer, Vector<Selection> selections, Int target):
    let screen = session_screen(game, viewer, selections)
    click_target(screen, game, target)
    selections = screen.selections

# Whether an action, by its number, is legal.
fun can_move(Game game, Int number) -> Bool:
    let any : AnyGameAction
    let moves = every_action(any)
    if number < 0 or number >= moves.size():
        return false
    return can apply(moves.get(number), game)

# Plays an action, by its number.
fun move_in_session(Game game, Int number):
    let any : AnyGameAction
    let moves = every_action(any)
    apply(moves.get(number), game)

# Plays 100 steps at random, starting again when a game ends. Returns 1 when there
# are problems. The commands it prints can be given to `play_ui`, up to the end of
# the first game.
fun fuzz_ui() -> Int:
    return fuzz(1, 100)

# Plays some steps at random. The same seed always plays the same games.
fun fuzz(Int seed, Int steps) -> Int:
    let fuzzer : Fuzzer<Game, AnyGameAction>
    let any : AnyGameAction
    fuzzer.random.set_seed(seed)
    fuzzer.moves = every_action(any)
    let game = play()
    let step = 0
    while step < steps:
        if game.is_done():
            print("# the game is over, this is a new one")
            game = play()
        if !fuzzer.step(game):
            game = play()
        step = step + 1
    return int(fuzzer.finish(steps) != 0)
