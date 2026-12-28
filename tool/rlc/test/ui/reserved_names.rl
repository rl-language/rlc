# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: python %S/reserved_names_test.py %pyscript %s %stdlib
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.mjs
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# Fields, arguments and functions named as keywords of Python or JavaScript, as
# members of the JavaScript wrapper, or as what the generated methods use. The
# interface gives them the names that the wrappers do.
# reserved_names_canvas.rl drives the same game in a browser.

# An argument cannot be a variable with its own name. The field can be in
# JavaScript.
# CHECK: from_ = self.indices[1]
# CHECK-NEXT: if not 0 <= from_ < 3:
# CHECK: state_ = self.indices[0]
# CHECK: new = 1
# CHECK: action.from_.value = from_
# CHECK-NEXT: action.state.value = state_
# CHECK-NEXT: action.new = new
# CHECK: function = ["with_", "can_with"]
# CHECK: x = "del_"
# CHECK: ("global", {{.*}}, "global_")
# CODE: const from = this.indices[1];
# CODE: const state_ = this.indices[0];
# CODE: const new_ = 1;
# CODE: action.from.value = from;
# CODE-NEXT: action.state.value = state_;
# CODE-NEXT: action.new = new_;
# CODE: function = ["with", "can_with"]
# CODE: ["then", {{.*}}, "then_"]

import ui.scene
import action

cls Lambda:
    Int del
    Int y

cls Tally:
    Int global
    Int then
    Int delete
    BInt<0, 3>[3][2] in_order
    BoundedVector<Lambda, 2> yield

    fun with() -> Int {self.global > 0}:
        return self.global + self.then

# the number that a click on a square passes as `amount`
fun typeof(Game game, Int raise) -> Int { raise < 2 }:
    return 10 * (raise + 1)

@classes
act play() -> Game:
    frm except : Tally
    frm lambda = 0
    let point : Lambda
    except.yield.append(point)
    while lambda < 1000:
        actions:
            act await(BInt<0, 3> from, BInt<0, 2> state, Int new)
                except.in_order[state.value][from.value] = 1
                except.global = except.global + new
            act nonlocal(Int typeof)
                except.then = except.then + typeof
                except.delete = except.delete + 1
        lambda = lambda + 1

map to_scene:
    Game -> Column<Field<Game.except>, Field<Game.lambda>>
    Tally -> Column<
        Field<Tally.in_order, Grid2D>,
        Field<Tally.global>,
        Field<Tally.then>,
        Field<Tally.delete>,
        Computed<Tally::with, Label<Text{prefix: "with "}>>,
        Field<Tally.yield, Scatter<Lambda.del, Lambda.y, Square<Style{"p"}>>>,
        Button<"Add", OnClick<GameNonlocal, Call<typeof, Constant<1>>>>,
        Button<"Illegal", OnClick<GameNonlocal, Call<typeof, Constant<2>>>>
    >
    BInt<0, 3> -> Switch<Square<Style{}>, Square<Style{"X"}>, Square<Style{"O"}>>

map simulation_events:
    for<X, Y> Game.except.in_order[Y][X] -> OnClick<GameAwait, X, Y, Constant<1>>
