# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %s --stdlib %stdlib --rlc rlc --frames 2
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

import ui.scene

cls Mark:
    Int number

@classes
act play() -> Game:
    frm count = 2
    act finish()

fun marks(Game game) -> Vector<Mark>:
    let result : Vector<Mark>
    let mark : Mark
    mark.number = game.count
    result.append(mark)
    return result

map to_scene:
    Game -> Computed<marks, List<Field<"number", Label<Text{}>>>>
