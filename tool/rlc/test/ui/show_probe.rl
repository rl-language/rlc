# What `show` says that can be clicked, for classes_drive.py, which compares it
# with what the window of pygame offers.

import ui.show

fun no_selections() -> Vector<Selection>:
    let selections : Vector<Selection>
    return selections

fun add_selection(Vector<Selection> selections, StringLiteral name, Int value):
    let made : Selection
    made.name = s(name)
    made.value = value
    selections.append(made)

# The legal targets, one on each line: the button, and the action or what is
# selected.
fun shown_targets(Game game, Int viewer, Vector<Selection> selections) -> String:
    let screen : Screen<AnyGameAction>
    screen.viewer = viewer
    screen.selections = selections
    show_game(screen, game)
    let out : String
    for target in screen.targets:
        if target.legal:
            out.append(to_string(target.button))
            out.append(" ")
            if target.is_select:
                out.append("select "s + s(target.selects) + " "s + to_string(target.value))
            else:
                out.append(to_string(target.action))
            out.append("\n")
    return out

# The text of an action, as above.
fun shown_action(AnyGameAction action) -> String:
    return to_string(action)

fun shown_text(Game game) -> String:
    let screen : Screen<AnyGameAction>
    screen.described = true
    show_game(screen, game)
    return screen.text()
