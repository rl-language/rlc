# RUN: python %S/new_kind_test.py %pyscript %s %stdlib %S
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: %wasm_build %s %t.out %stdlib/learn.rl
# RUN: %canvas_drive %t.out %t.mjs %stdlib/ui/canvas/base.mjs --pixel 40,12 --click HealthBar:0,1 --pixel 40,12 --pixel 80,12 | FileCheck %s
# REQUIRES: has_pygame, has_wasm, has_playwright
# UNSUPPORTED: interpret

# The example of a new kind in docs/sphinx_doc/interface-details.md, for both backends.

# CHECK: pixel 40,12 is 0,128,0
# CHECK: click HealthBar 0 1: changed
# CHECK-NEXT: pixel 40,12 is 0,128,0
# CHECK-NEXT: pixel 80,12 is 220,220,220
import action
import ui.scene
import ui.emittable

@classes
act play() -> Game:
    frm health = 10
    while health > 0:
        act hit()
            health = health - 5

# A bar whose length says how large a number is between 0 and Max.
cls<Int Max, Int Width> Bar:
    Bool unused

fun<Int Max, Int Width> is_drawable(Bar<Max, Width> kind):
    return

gen python_bar(Int most, Int width):
    """
    def measure(self, value, ctx):
        return (@width@, 12)

    def draw(self, surface, value, ctx):
        surface.fill(ctx.theme.cell, self.rect)
        filled = self.rect.w * max(0, as_number(value)) // @most@
        surface.fill("green4", (self.rect.topleft, (filled, self.rect.h)))
    """

gen javascript_bar(Int most, Int width):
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

fun<G, Language L, V, C, P, Int Max, Int Width> emit(Emitter<G, L> out, Bar<Max, Width> kind, V value, Cursor<C, P> cursor) -> Emitted:
    let made = widget_class(out, "Node", "bar")
    if is_python(out):
        add_text(out, made, python_bar(Max, Width))
    else:
        add_text(out, made, javascript_bar(Max, Width))
    return made

fun<Int Max, Int Width> is_clickable(Bar<Max, Width> kind):
    return

map to_scene:
    Game -> Field<Game.health, Bar<10, 100>>

map simulation_events:
    Game.health -> OnClick<GameHit>
