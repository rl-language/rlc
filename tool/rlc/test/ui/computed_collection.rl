# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: grep 'callback(state, "take", self.indices\[0\])' %t.py
# RUN: grep 'callback(state, "take", this.indices\[0\])' %t.mjs
# RUN: env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %s --stdlib %stdlib --rlc rlc --frames 2
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

import ui.scene

cls Mark:
    Int number

cls Marks:
    Vector<Mark> list

@classes
act play() -> Game:
    frm count = 2
    act finish()

fun marks(Game game) -> Marks:
    let result : Marks
    let mark : Mark
    mark.number = game.count
    result.list.append(mark)
    return result

fun take(Game game, Int mark) { mark < game.count }:
    game.count = game.count - 1

map to_scene:
    Game -> Computed<marks, Field<"list", List<Framed<Field<"number", Label<Text{}>>>>>>

# the path of what marks returns starts at its type
map simulation_events:
    for<I> Marks.list[I] -> OnClick<Callback<take>, I>
