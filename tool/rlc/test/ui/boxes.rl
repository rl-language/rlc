# Boxed, Paragraph, ComputedFor, OnHover, Tooltip and to_theme, for both backends.
# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/boxes_test.py %pyscript %s %stdlib %S
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: %wasm_build %s %t.out %stdlib/learn.rl
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --pixel 2,2 --pixel 9,9 --pixel 100,8 --pixel 100,60 --pixel 150,60 --pixel 20,205 --hover 1 --pixel 20,205 --print "ui.state.selection.looked" --rest --pixel 100,60 --click 1,1 --click 0,1 --hover 0 --pixel 20,205 --print "ui.state.selection.looked" | FileCheck %s
# REQUIRES: has_pygame, has_wasm, has_playwright
# UNSUPPORTED: interpret

# CODE: class GameComputedFor(ComputedFor):
# CODE: def result(self, state):
# CODE-NEXT: return call(state, "piece_card", selected(state, "looked"))
# CODE: return call(state, "secret_card", selected(state, "looked"), state.viewer)
# CODE: class Scene(Root):
# CODE: theme = dict(background=(10, 20, 30), text=(200, 210, 220))
import ui.scene
import action

@classes
act play() -> Game:
    frm pieces = [1, 2]
    while pieces[0] + pieces[1] != 0:
        act take(Int piece) {
            piece >= 0,
            piece < 2,
            pieces[piece] != 0
        }
        pieces[piece] = pieces[piece] - 1

cls Card:
    String text

fun piece_card(Game game, Int piece) -> Card { game.pieces[piece] != 0 }:
    let card : Card
    card.text = to_string(piece)
    return card

# only the player with the number of the piece sees it
fun secret_card(Game game, Int piece, Int viewer) -> Card { piece == viewer }:
    return piece_card(game, piece)

fun rules(Game game) -> String:
    return "take a piece with a click, until none of them is left"s

map to_theme:
    Game -> Theme<Colors{background: Rgb{r: 10, g: 20, b: 30}, text: Rgb{r: 200, g: 210, b: 220}}>

map to_scene:
    Game -> Column<
        Boxed<Area{width: 200, height: 80, padding: 10, radius: 12, color: Rgb{r: 40, g: 50, b: 60}, border: Rgb{r: 250, g: 0, b: 0}}, Field<Game.pieces>>,
        Boxed<Area{width: 200, height: 90}, Computed<rules, Paragraph<150>>>,
        ComputedFor<piece_card, Boxed<Area{width: 60, height: 40, color: Rgb{r: 0, g: 0, b: 200}, centered: true}, Field<Card.text>>, Selected<"looked">>,
        Tooltip<"looked", Boxed<Area{width: 100, height: 60, color: Rgb{r: 0, g: 120, b: 0}}, Caption<"">>>,
        Tooltip<"looked", ComputedFor<secret_card, Boxed<Area{width: 140, height: 20, color: Rgb{r: 200, g: 0, b: 200}}, Field<Card.text>>, Selected<"looked">>>,
        Tooltip<"another", Boxed<Area{width: 200, height: 200, color: Rgb{r: 120, g: 0, b: 0}}, Caption<"">>>
    >
    Game.pieces[Int] -> Framed<Label<Text{}>>

map simulation_events:
    for<I> Game.pieces[I] -> Events<OnClick<GameTake, I>, OnHover<Select<"looked">, I>>

# the background of the theme, also outside of the round corner of the box
# CHECK: pixel 2,2 is 10,20,30
# CHECK-NEXT: pixel 9,9 is 10,20,30
# CHECK-NEXT: pixel 100,8 is 250,0,0
# CHECK-NEXT: pixel 100,60 is 40,50,60
# CHECK-NEXT: pixel 150,60 is 40,50,60
# nothing is looked at yet, and the canvas ends above
# CHECK-NEXT: pixel 20,205 is 0,0,0
# CHECK-NEXT: pixel 20,205 is 0,0,200
# CHECK-NEXT: ui.state.selection.looked = 1
# the tooltip of that selection, over the box, after a while
# CHECK-NEXT: pixel 100,60 is 0,120,0
# CHECK-NEXT: click {{.*}} 1 1: changed
# CHECK-NEXT: click {{.*}} 0 1: changed
# the precondition of piece_card does not hold for a piece that is gone
# CHECK-NEXT: pixel 20,205 is 0,0,0
# CHECK-NEXT: ui.state.selection.looked = 0
# CHECK-NEXT: page errors 0
