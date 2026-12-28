# An interpreted session for a parameterless play() action.
import ui.text

act interact_ui() -> TextSession:
    frm game = play()
    frm view : TextView
    print(describe_ui(game, view))
    while !game.is_done() and view.count > 0:
        act click(Int id) { id >= 0, id < view.count }
        let applied = click_ui(game, view, id)
        assert(applied, "UI interaction changed during replay")
        print(describe_ui(game, view))
