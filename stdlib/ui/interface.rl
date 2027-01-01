# The source of the interface of a game, in Python for pygame or in JavaScript
# for a browser.

import ui.emit_shown
import ui.emit_parts
import ui.emit_actions
import ui.emit_animations

# Returns the interface of a game as Python classes, for the base classes of
# python/rlc/pygame_ui/base.py.
fun<T> python_classes(T game) -> String:
    let out : Emitter<T, Language::python>
    return write_interface(out, game)

# Returns the interface of a game as JavaScript classes, for the base classes
# of stdlib/ui/canvas/base.mjs. They read the game through the wrapper that
# rlc --javascript writes.
fun<T> javascript_classes(T game) -> String:
    export_runtime_functions()
    let out : Emitter<T, Language::javascript>
    return write_interface(out, game)

# The same classes, which also say where the rules behind each widget are:
# see sourceAt of stdlib/ui/canvas/base.mjs.
fun<T> javascript_classes_with_sources(T game) -> String:
    export_runtime_functions()
    let out : Emitter<T, Language::javascript>
    out.editor = true
    return "import { located as _located, locatedButton as _action_button } from \"./base.mjs\";\n"s + write_interface(out, game)

# Finds the mistakes in the interface of a game that `rlc-pygame` finds, such as a rule
# of `simulation_events` without a widget to click. It writes nothing.
fun<T> check_interface(T game):
    let out : Emitter<T, Language::python>
    out.only_checks = true
    emit_game(out, game)

# Keeps the functions that stdlib/ui/canvas/base.mjs and the wrapper call in
# every game, if the game has them. A call that is added there needs its name
# here.
fun export_runtime_functions():
    export_always("apply")
    export_always("enumerate")
    export_always("get")
    export_always("get_current_player")
    export_always("is_done")
    export_always("resumption_group")
    export_always("s")
    export_always("size")
    export_always("to_string")

fun<G, Language L> write_interface(Emitter<G, L> out, G game) -> String:
    let scene = emit_game(out, game)
    let theme : to_theme(G)
    let colors = ""s
    for name, given of theme:
        if given is Colors:
            colors = theme_text(out, given)
    if is_python(out):
        return trimmed(out, python_module(out, out.module, child_code(out, scene), colors)) + "\n"s
    return trimmed(out, javascript_module(out, out.module, child_code(out, scene), colors)) + "\n"s

# Writes the classes of the whole game, and returns the widget that shows it.
fun<G, Language L> emit_game(Emitter<G, L> out, G game) -> Child:
    let root : Cursor<Path<G>, Events<>>
    root.code = root_code(out)
    return emit_value(out, game, root).child

# The colors of a theme that differ from those of the runtimes, or nothing.
fun<G, Language L> theme_text(Emitter<G, L> out, Colors colors) -> String:
    let entries : Vector<String>
    add_color(out, entries, "background", colors.background)
    add_color(out, entries, "text", colors.text)
    add_color(out, entries, "cell", colors.button)
    add_color(out, entries, "active", colors.active)
    add_color(out, entries, "secondary", colors.secondary)
    add_color(out, entries, "hover", colors.hover)
    add_color(out, entries, "selected", colors.selected)
    if entries.size() == 0:
        return ""s
    return field_text(out, "theme", dictionary_code(out, entries))

gen<G, Language L> python_module(Emitter<G, L> out, String declared, String scene, String theme):
    """
    # The pygame interface of the game, written by stdlib/ui/interface.rl.
    from rlc.pygame_ui.base import *


    @declared@# the whole game
    class Scene(Root):
        child = @scene@
        @if theme.size() != 0:
        @theme@
        @end


    build = Scene
    """

gen<G, Language L> javascript_module(Emitter<G, L> out, String declared, String scene, String theme):
    """
    // The canvas interface of the game, written by stdlib/ui/interface.rl.
    import {
      @runtime_classes(out)@,
      as_text, as_number, items, current_value, ask, call, pixel, resultOf, select, look, selected,
    } from "./base.mjs";

    @declared@// the whole game
    export class Scene extends Root {
      static child = @scene@;
      @if theme.size() != 0:
      @theme@
      @end
    }

    export const build = Scene;
    """
