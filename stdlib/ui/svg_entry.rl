# An interpreted session for a parameterless play() action.
import ui.svg

act interact_svg() -> SvgSession:
    frm game = play()
    frm view : TextView
    print(render_svg(game, view))
    while !game.is_done() and view.count > 0:
        act click(Int id) { id >= 0, id < view.count }
        let applied = click_ui(game, view, id)
        assert(applied, "UI interaction changed during replay")
        print(render_svg(game, view))

# Export the opening frame with --interpret=preview_svg.
fun preview_svg() -> String:
    let game = play()
    return render_svg(game)
