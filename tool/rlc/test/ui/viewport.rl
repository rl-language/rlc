# Viewport, Scaled and WithTooltip, for both backends.
# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/viewport_test.py %pyscript %s %stdlib %S
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: %wasm_build %s %t.out %stdlib/learn.rl
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --pixel 60,60 --pixel 100,100 --pixel 160,60 --wheel 108,108,2000 --pixel 100,100 --pixel 116,100 --drag 60,60,-150,0 --pixel 60,60 --pixel 60,180 --click 1,1 | FileCheck %s
# REQUIRES: has_pygame, has_wasm, has_playwright
# UNSUPPORTED: interpret

# CODE: size = (200, 200)
# CODE-NEXT: most = 200
# CODE: percent = 300
import ui.scene
import action

cls Tile:
    BInt<0, 4> kind

cls Card:
    Int owner

@classes
act play() -> Game:
    frm tiles : Tile[2][2]
    frm cards : Card[2]
    frm marked = -1
    let i = 0
    while i < 4:
        tiles[i / 2][i % 2].kind.value = i
        i = i + 1
    cards[1].owner = 1
    while marked != 3:
        actions:
            act mark(Int x, Int y) { x >= 0, y >= 0, x < 2, y < 2 }
            marked = x * 2 + y
            act take(Int card) { card >= 0, card < 2 }
            marked = 4 + card

# four tiles of 200 pixels in a window of 200 pixels
using Red = Filled<Rectangle{width: 200, height: 200, color: Rgb{r: 200, g: 0, b: 0}}>
using Green = Filled<Rectangle{width: 200, height: 200, color: Rgb{r: 0, g: 150, b: 0}}>
using Blue = Filled<Rectangle{width: 200, height: 200, color: Rgb{r: 0, g: 0, b: 200}}>
using Black = Filled<Rectangle{width: 200, height: 200, color: Rgb{r: 10, g: 10, b: 10}}>
# a card, which its owner sees larger beside the mouse, over a button
using Front = Filled<Rectangle{width: 20, height: 20, color: Rgb{r: 0, g: 100, b: 100}}>

map to_scene:
    Game -> Boxed<Area{width: 420, height: 260}, Unmarked<Row<
        WithSizes<Sizes{gap: 0}, Viewport<View{width: 200, height: 200, max_zoom: 200}, Field<"tiles">>>,
        Field<"cards">
    >>>
    Tile[2][2] -> Grid2D
    Tile -> Field<"kind", Switch<Red, Blue, Green, Black>>
    Card -> WithTooltip<Front, OwnerOnly<Scaled<300, Front>>>

map simulation_events:
    for<I, J> Game.tiles[I][J] -> OnClick<GameMark, I, J>
    for<I> Game.cards[I] -> OnClick<GameTake, I>

# all of it, then twice as large around the middle, then moved to its right
# CHECK: pixel 60,60 is 200,0,0
# CHECK-NEXT: pixel 100,100 is 200,0,0
# CHECK-NEXT: pixel 160,60 is 0,0,200
# CHECK-NEXT: pixel 100,100 is 200,0,0
# CHECK-NEXT: pixel 116,100 is 0,0,200
# CHECK-NEXT: pixel 60,60 is 0,0,200
# CHECK-NEXT: pixel 60,180 is 10,10,10
# CHECK-NEXT: click {{.*}} 1 1: changed
# CHECK-NEXT: page errors 0
