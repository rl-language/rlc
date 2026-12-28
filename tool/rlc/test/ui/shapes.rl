# Filled, Disc, Polygon, Framed, Unmarked and the color of a WithSizes, for both backends.
# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/shapes_test.py %pyscript %s %stdlib %S
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: %wasm_build %s %t.out %stdlib/learn.rl
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --pixel 12,12 --pixel 50,34 --pixel 50,22 --pixel 150,34 --pixel 80,90 --pixel 95,80 --print "ui.game.piece.wounds" --click PieceDisc:0,1 --print "ui.game.piece.wounds" --pixel 50,34 --click StringWithEvents,1 --print "ui.game.words" | FileCheck %s
# REQUIRES: has_pygame, has_wasm, has_playwright
# UNSUPPORTED: interpret

# CODE: class GameFilled(Filled):
# CODE-NEXT: size = (100, 100)
# CODE-NEXT: color = (10, 90, 20)
# CODE: class PieceDisc(Disc):
# CODE: function = "piece_radius"
# CODE: class StringWithEvents(Framed):
# CODE: style = dict(text=(200, 0, 0))
import ui.scene
import action

cls Piece:
    Int wounds

@classes
act play() -> Game:
    frm piece : Piece
    piece.wounds = 3
    frm words = 0
    while words < 5:
        actions:
            act wound() {piece.wounds > 0}
                piece.wounds = piece.wounds - 1
            act speak()
                words = words + 1

fun piece_radius(Piece piece) -> Int { piece.wounds > 0 }:
    return piece.wounds * 10

cls Corner:
    Int x
    Int y

fun corner(Int x, Int y) -> Corner:
    let out : Corner
    out.x = x
    out.y = y
    return out

# a triangle at the bottom of the table, while the piece has wounds
fun hill(Game game) -> Vector<Corner> { game.piece.wounds > 0 }:
    let out : Vector<Corner>
    out.append(corner(60, 100))
    out.append(corner(100, 100))
    out.append(corner(80, 70))
    return out

fun word(Game game) -> String:
    return "said "s + to_string(game.words)

using Table = Filled<Rectangle{width: 100, height: 100, color: Rgb{r: 10, g: 90, b: 20}}>

map to_scene:
    Piece -> Disc<piece_radius, Circle{color: blue}, Field<Piece.wounds>>
    Game -> Row<
        Layers<Table, Polygon<hill, Stroke{color: Rgb{r: 120, g: 80, b: 40}}>, Unmarked<Field<Game.piece>>>,
        WithSizes<Sizes{color: Rgb{r: 200, g: 0, b: 0}}, Computed<word, WithEvents<Framed<Label<Text{}>>, OnClick<GameSpeak>>>>,
        Filled<Rectangle{width: 5, height: 5}>
    >

map simulation_events:
    Game.piece -> OnClick<GameWound>

# CHECK: pixel 12,12 is 10,90,20
# CHECK-NEXT: pixel 50,34 is 0,0,255
# CHECK-NEXT: pixel 50,22 is 0,0,255
# CHECK-NEXT: pixel 150,34 is 220,220,220
# CHECK-NEXT: pixel 80,90 is 120,80,40
# CHECK-NEXT: pixel 95,80 is 10,90,20
# CHECK-NEXT: ui.game.piece.wounds = 3
# CHECK-NEXT: click PieceDisc 0 1: changed
# CHECK-NEXT: ui.game.piece.wounds = 2
# the disc is smaller
# CHECK-NEXT: pixel 50,34 is 10,90,20
# CHECK-NEXT: click StringWithEvents 1 1: changed
# CHECK-NEXT: ui.game.words = 1
# CHECK-NEXT: page errors 0
