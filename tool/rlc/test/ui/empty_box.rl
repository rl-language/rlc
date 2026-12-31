# A Boxed around Unseen keeps its size and takes clicks. One around something
# that is hidden now does not show. Both in the text and in both backends.
# RUN: rlc %s -i %stdlib --interpret=show | FileCheck %s --check-prefix=TEXT
# RUN: rlc %s -i %stdlib --interpret=pygame -o %t.py
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/empty_box_test.py %pyscript %s %stdlib %S
# RUN: rlc %s -i %stdlib --interpret=canvas -o %t.mjs
# RUN: %wasm_build %s %t.out --entry=learn
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --pixel 30,30 --click 1 --pixel 30,30 --pixel 100,30 --click 0 --pixel 30,30 | FileCheck %s
# REQUIRES: has_pygame, has_wasm, has_playwright
# UNSUPPORTED: interpret
import ui.scene
import action

@classes
act play() -> Game:
    frm board : BInt<0, 2>[2]
    frm marks = 0
    while marks != 2:
        act mark(BInt<0, 2> x) { board[x.value] == 0 }
        board[x.value] = 1
        marks = marks + 1

fun is_over(Game game) -> Bool:
    return game.is_done()

using Empty = Boxed<Area{width: 60, height: 60}, Unseen>

map to_theme:
    Game -> Theme<Colors{background: Rgb{r: 10, g: 20, b: 30}}>

map to_scene:
    Game -> Column<
        WithSizes<Sizes{gap: 10}, Field<Game.board, Unmarked<Grid<2, Switch<Empty, Filled<Rectangle{width: 60, height: 60, color: Rgb{r: 0, g: 0, b: 200}}>>>>>>,
        Boxed<Area{width: 200, height: 100, color: Rgb{r: 200, g: 0, b: 0}}, When<is_over, Caption<"over">>>
    >

map simulation_events:
    for<X> Game.board[X] -> OnClick<GameMark, X>

# TEXT: [0]: Switch > Boxed<Area{width: 60, height: 60}> {{.*}} 60x60 {{.*}}GameMark {x: 0}
# TEXT-NEXT: [1]: Switch > Boxed<Area{width: 60, height: 60}> {{.*}} 60x60 {{.*}}GameMark {x: 1}
# TEXT-NOT: 200x100
# TEXT-NOT: nothing to click

# CODE: class {{.*}}(Boxed):
# CODE-NEXT: size = (60, 60)
# CODE-NOT: Unseen

# CHECK: pixel 30,30 is 10,20,30
# CHECK-NEXT: click {{.*}} 1 {{.*}}: changed
# CHECK-NEXT: pixel 30,30 is 10,20,30
# CHECK-NEXT: pixel 100,30 is 0,0,200
# CHECK-NEXT: click {{.*}} 0 {{.*}}: changed
# CHECK-NEXT: pixel 30,30 is 0,0,200
# CHECK-NEXT: page errors 0
