# RUN: python %S/new_kind_test.py %pyscript %s %stdlib %S
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: %wasm_build %s %t.out %stdlib/learn.rl
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --pixel 40,12 --click HealthBar:0,1 --pixel 40,12 --pixel 80,12 | FileCheck %s
# REQUIRES: has_pygame, has_wasm, has_playwright
# UNSUPPORTED: interpret

# The example of a new kind in docs/pygame_ui.md, for both backends.

# CHECK: pixel 40,12 is 0,128,0
# CHECK: click HealthBar 0 1: changed
# CHECK-NEXT: pixel 40,12 is 0,128,0
# CHECK-NEXT: pixel 80,12 is 220,220,220
import action
import ui.scene
import ui.python_classes
import ui.javascript_classes

@classes
act play() -> Game:
    frm health = 10
    while health > 0:
        act hit()
            health = health - 5

# A bar whose length says how large a number is between 0 and Max.
cls<Int Max, Int Width> Bar:
    Bool unused

gen bar_body(Python language, Int most, Int width):
    """
    def measure(self, value, ctx):
        return (@width@, 12)

    def draw(self, surface, value, ctx):
        surface.fill(ctx.theme.cell, self.rect)
        filled = self.rect.w * max(0, as_number(value)) // @most@
        surface.fill("green4", (self.rect.topleft, (filled, self.rect.h)))
    """

gen bar_body(JavaScript language, Int most, Int width):
    """
    measure(value, ctx) {
      return [@width@, 12];
    }

    draw(value, ctx) {
      const { x, y, w, h } = this.rect;
      ctx.g.fillStyle = ctx.theme.cell;
      ctx.g.fillRect(x, y, w, h);
      ctx.g.fillStyle = "green";
      ctx.g.fillRect(x, y, w * Math.max(0, as_number(value)) / @most@, h);
    }
    """

fun<Int Max, Int Width, V, G, P> widget_of(Bar<Max, Width> kind, V value, Emitter<G, Python> out, String expr, P pending) -> Emitted:
    return widget_class("Node"s, bar_body(out.language, Max, Width), "bar"s)

fun<Int Max, Int Width, V, G, P> widget_of(Bar<Max, Width> kind, V value, Emitter<G, JavaScript> out, String expr, P pending) -> Emitted:
    return widget_class("Node"s, bar_body(out.language, Max, Width), "bar"s)

map behaviours:
    for<Int Max, Int Width> Bar<Max, Width> -> ClickTarget

map to_scene:
    Game -> Field<"health", Bar<10, 100>>

map simulation_events:
    Game.health -> OnClick<GameHit>
