# RUN: split-file %s %t.dir
# RUN: rlc %S/computed_collection.rl %t.dir/session.rl -i %stdlib --interact=interactive_ui < %t.dir/clicks | FileCheck %s
# UNSUPPORTED: interpret

# CHECK: [2]
# CHECK-NEXT: 0. click <id: Int>
# CHECK-NEXT: > Invalid or unavailable action
# CHECK-NEXT: > [1]
# CHECK-NEXT: 0. click <id: Int>
# CHECK-NEXT: > [0]
# CHECK-NOT: click

#--- clicks
click 3
click 0
0 0
#--- session.rl
import ui.text

fun<Function F, I> dispatch(Game game, OnClick<ActionFrom<F>, I> handler, Int index):
    if can F(game, index):
        let move = F(game, index)
        if move is ApplicableTo<Game>:
            if can apply(move, game):
                apply(move, game)

fun click_mark(Game game, Int id):
    let handler : simulation_events(indexed_path(Marks.list))
    dispatch(game, handler, id)

act interactive_ui() -> UISession:
    frm game = play()
    while !game.is_done():
        print(render_text(game))
        act click(Int id) { id == 0 }
        click_mark(game, id)
    print(render_text(game))
