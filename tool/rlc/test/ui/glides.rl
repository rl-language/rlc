# Glides and Tinted, for both backends.
# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/glides_test.py %pyscript %s %stdlib %S
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: %wasm_build %s %t.out %stdlib/learn.rl
# The clock of the page is set by hand, so that no frame depends on how fast it is.
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --print "ui.now = 0, ui.ctx.clock.now = () => ui.now" --pixel 28,28 --pixel 28,68 --pixel 28,98 --pixel 40,152 --click MoveButton,1 --pixel 28,28 --pixel 28,98 --print "ui.now = 100, ui.ctx.redraw()" --pixel 68,28 --pixel 28,28 --pixel 28,68 --pixel 110,152 --print "ui.ctx.animations.map(({ playing }) => playing.join())" --click MoveButton,1 --pixel 68,28 --print "ui.now = 200, ui.ctx.redraw()" --pixel 108,28 --click MoveButton,1 --print "ui.now = 250, ui.ctx.redraw()" --pixel 95,28 --pixel 108,28 --click MoveButton,1 --pixel 95,28 --print "ui.now = 500, ui.ctx.redraw()" --pixel 108,28 --click MoveButton,1 --print "ui.ctx.clock.moving = false" --click MoveButton,1 --pixel 28,28 | FileCheck %s
# REQUIRES: has_pygame, has_wasm, has_playwright
# UNSUPPORTED: interpret

# CODE: class PiecesTinted(Tinted):
# CODE-NEXT: function = "piece_color"
# CODE: class PiecesGlides(Placed):
# CODE: stack = True
# CODE: glides = 200
# CODE: class BannerTinted(Tinted):
# CODE: names = ["none", "red",
# CODE: class SpotsGlides(Scatter):
# CODE: glides = 100
import ui.scene
import action

cls Pixel:
    Int x
    Int y

cls Piece:
    Int owner
    Int at

cls Banner:
    Int owner

cls Spot:
    Int x
    Int y

@classes
act play() -> Game:
    frm pieces : Piece[2]
    pieces[1].owner = 1
    frm spots : Spot[1]
    frm banner : Banner
    frm moves = 0
    while moves < 9:
        act move_piece()
        moves = moves + 1
        # to the right twice, and back
        pieces[0].at = moves % 3
        banner.owner = moves % 3
        spots[0].x = moves % 3

# the first one moves, and the other is under it
fun piece_at(Game game, Int piece) -> Pixel:
    let out : Pixel
    out.x = 20 + 80 * game.pieces[piece].at
    if game.pieces[piece].at == 2:
        out.x = 100
    out.y = 20 + 40 * piece
    return out

fun piece_color(Piece piece) -> Rgb:
    if piece.owner == 0:
        return rgb(0, 0, 200)
    return rgb(200, 0, 0)

# nothing is shown for the last one
fun banner_color(Banner banner) -> Palette { banner.owner != 2 }:
    if banner.owner == 0:
        return Palette::orange
    return Palette::none

map to_scene:
    Piece -> Tinted<piece_color, Ring<Circle{radius: 10, color: tint}>>
    Banner -> Tinted<banner_color, Boxed<Area{width: 40, height: 20, color: tint}, WithSizes<Sizes{color: tint}, Caption<"">>>>
    Game -> Column<
        Layers<
            Filled<Rectangle{width: 140, height: 80, color: Rgb{r: 10, g: 90, b: 20}}>,
            Field<Game.pieces, Glides<200, Stacked<PlacedAt<piece_at>>>>
        >,
        Field<Game.banner>,
        Layers<Filled<Rectangle{width: 210, height: 64, color: tint}>, Field<Game.spots, Glides<100, Scatter<Spot.x, Spot.y, Ring<Circle{radius: 32, color: red}>>>>>,
        Button<"Move", OnClick<GameMovePiece>>
    >

# CHECK: pixel 28,28 is 0,0,200
# CHECK-NEXT: pixel 28,68 is 200,0,0
# CHECK-NEXT: pixel 28,98 is 255,165,0
# CHECK-NEXT: pixel 40,152 is 255,0,0
# it leaves from where it was, while the color changes at once
# CHECK-NEXT: click MoveButton 0 1: changed
# CHECK-NEXT: pixel 28,28 is 0,0,200
# CHECK-NEXT: pixel 28,98 is 250,250,250
# in the middle, while the one of the Scatter has arrived and the other did not move
# CHECK-NEXT: ui.now = 100
# CHECK-NEXT: pixel 68,28 is 0,0,200
# CHECK-NEXT: pixel 28,28 is 10,90,20
# CHECK-NEXT: pixel 28,68 is 200,0,0
# CHECK-NEXT: pixel 110,152 is 255,0,0
# CHECK-NEXT: playing.join()) = 0,
# a move that leaves it where it goes does not stop it
# CHECK-NEXT: click MoveButton 0 1: changed
# CHECK-NEXT: pixel 68,28 is 0,0,200
# CHECK-NEXT: ui.now = 200
# CHECK-NEXT: pixel 108,28 is 0,0,200
# on the way back it is slow at first, and then turns where it is
# CHECK-NEXT: click MoveButton 0 1: changed
# CHECK-NEXT: ui.now = 250
# CHECK-NEXT: pixel 95,28 is 0,0,200
# CHECK-NEXT: pixel 108,28 is 10,90,20
# CHECK-NEXT: click MoveButton 0 1: changed
# CHECK-NEXT: pixel 95,28 is 0,0,200
# CHECK-NEXT: ui.now = 500
# CHECK-NEXT: pixel 108,28 is 0,0,200
# without animations it is there at once
# CHECK-NEXT: click MoveButton 0 1: changed
# CHECK-NEXT: ui.ctx.clock.moving = false
# CHECK-NEXT: click MoveButton 0 1: changed
# CHECK-NEXT: pixel 28,28 is 0,0,200
# CHECK-NEXT: page errors 0
