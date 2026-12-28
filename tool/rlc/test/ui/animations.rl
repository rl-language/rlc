# Animation, Lasts, Delayed, Travels, Rises, Follows and Expands, for both backends.
# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/animations_test.py %pyscript %s %stdlib %S
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: %wasm_build %s %t.out %stdlib/learn.rl
# The clock of the page is set by hand, so that no frame depends on how fast it is.
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --print "ui.now = 0, ui.ctx.clock.now = () => ui.now" --click ShootButton,1 --print "ui.game.hits" --pixel 18,58 --print "ui.now = 200, ui.ctx.redraw()" --pixel 58,58 --pixel 18,58 --pixel 58,18 --print "ui.now = 399, ui.ctx.redraw()" --pixel 98,58 --print "ui.now = 520, ui.ctx.redraw()" --pixel 98,58 --pixel 98,68 --print "ui.now = 900, ui.ctx.redraw()" --pixel 98,58 --pixel 98,68 --print "ui.ctx.animations.map(({ playing }) => playing.length)" --print "ui.ctx.targets.length" | FileCheck %s
# REQUIRES: has_pygame, has_wasm, has_playwright
# UNSUPPORTED: interpret

# CODE: class ShotLasts(Lasts):
# CODE: class ShotsAnimation(Animation):
# CODE-NEXT: before = "GameShoot"
# CODE-NEXT: function = "shots"
# CODE-NEXT: many = True
import ui.scene
import range
import action

cls Pixel:
    Int x
    Int y

fun pixel(Int x, Int y) -> Pixel:
    let out : Pixel
    out.x = x
    out.y = y
    return out

cls Shot:
    Pixel start
    Pixel end

cls Points:
    Pixel at
    String text

@classes
act play() -> Game:
    frm hits = 0
    while hits < 3:
        act shoot(frm Int damage) {damage > 0, damage < 3}
        hits = hits + 1

# two shots, one under the other, except for the last hit of the game
fun shots(Game game, GameShoot action) -> Vector<Shot> { game.hits < 2 }:
    let out : Vector<Shot>
    for i in range(2):
        let shot : Shot
        shot.start = pixel(10, 50 + 30 * i)
        shot.end = pixel(90, 50 + 30 * i)
        out.append(shot)
    return out

# how much a shot takes, counting the hits before it
fun points(Game game, GameShoot action) -> Points:
    let out : Points
    out.at = pixel(90, 40)
    out.text = "-"s + to_string(action.damage * 10 + game.hits)
    return out

# the path of a shell, 40 pixels high in the middle
fun arc(Shot shot, Int progress) -> Pixel:
    let done = progress - 500
    return pixel(shot.start.x + (shot.end.x - shot.start.x) * progress / 1000, shot.start.y - 40 + 40 * done * done / 250000)

using Bullet = Ring<Circle{radius: 4, color: Rgb{r: 250, g: 200, b: 0}}>
using Shell = Ring<Circle{radius: 4, color: Rgb{r: 0, g: 0, b: 200}}>

map to_scene:
    Game -> Column<
        Layers<
            Filled<Rectangle{width: 120, height: 120, color: Rgb{r: 10, g: 90, b: 20}}>,
            Animation<GameShoot, shots>,
            Animation<GameShoot, points>
        >,
        Button<"Shoot", OnClick<GameShoot, Constant<2>>>
    >
    Shot -> Layers<
        Lasts<400, Layers<Travels<Shot.start, Shot.end, Bullet>, Follows<arc, Shell>>>,
        Delayed<400, Lasts<200, Expands<Shot.end, Circle{radius: 20, color: Rgb{r: 240, g: 80, b: 0}}>>>
    >
    Points -> Lasts<800, Rises<Points.at, 30, Field<Points.text>>>

# CHECK: click ShootButton 0 1: changed
# CHECK-NEXT: ui.game.hits = 1
# CHECK-NEXT: pixel 18,58 is 0,0,200
# CHECK-NEXT: ui.now = 200
# CHECK-NEXT: pixel 58,58 is 250,200,0
# CHECK-NEXT: pixel 18,58 is 10,90,20
# CHECK-NEXT: pixel 58,18 is 0,0,200
# CHECK-NEXT: ui.now = 399
# CHECK-NEXT: pixel 98,58 is 0,0,200
# CHECK-NEXT: ui.now = 520
# CHECK-NEXT: pixel 98,58 is 240,80,0
# the circle has 12 of its 20 pixels
# CHECK-NEXT: pixel 98,68 is 240,80,0
# CHECK-NEXT: ui.now = 900
# CHECK-NEXT: pixel 98,58 is 10,90,20
# CHECK-NEXT: pixel 98,68 is 10,90,20
# CHECK-NEXT: playing.length) = 0,0
# CHECK-NEXT: ui.ctx.targets.length = 1
# CHECK-NEXT: page errors 0
