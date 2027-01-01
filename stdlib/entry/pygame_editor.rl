# The pygame interface with source positions for rlc-pygame --editor.
import string
import ui.interface

fun<G> pygame_editor(G game) -> String:
    let out : Emitter<G, Language::python>
    out.editor = true
    return "from rlc.pygame_ui.editor import located as _located, ButtonLocations as _ButtonLocations\n_action_button = _ButtonLocations()\n"s + write_interface(out, game)
