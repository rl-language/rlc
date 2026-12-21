# RUN: split-file %s %t
# RUN: not rlc %t/arity.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=ARITY
# RUN: not rlc %t/wrong.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=WRONG
# RUN: not rlc %t/owner.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=OWNER
# RUN: not rlc %t/signature.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=SIGNATURE
# RUN: not rlc %t/field.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=FIELD
# RUN: not rlc %t/missing.rl -i %stdlib --interpret=inspect_ui -o %t.out 2>&1 | FileCheck %s --check-prefix=MISSING
# RUN: not rlc %t/duplicate.rl -i %stdlib --interpret=inspect_ui -o %t.out 2>&1 | FileCheck %s --check-prefix=DUP
# RUN: not rlc %t/inline.rl -i %stdlib --interpret=inspect_ui -o %t.out 2>&1 | FileCheck %s --check-prefix=INLINE
# RUN: not rlc %t/nested.rl -i %stdlib --interpret=inspect_ui -o %t.out 2>&1 | FileCheck %s --check-prefix=NESTED
# RUN: not rlc %t/missing.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=NAMED
# UNSUPPORTED: interpret

# Mistakes in the events of a scene. The backends read the indices
# of a widget from its path, as for<X> Game.values[X] captures them. Named
# indices, as Index<"x">, are only resolved by ui.inspect, which reports
# their mistakes, and the backends refuse them.
# ARITY: arity.rl:6:30: error: GamePick expects 1 UI binding, received 2
# ARITY-NEXT: for<X> Game.values[X] -> OnClick<GamePick, X, X>
# WRONG: wrong.rl:6:30: error: UI index requires an Int, BInt or Bool action argument
# OWNER: owner.rl:6:30: error: UI action cannot be applied to this game
# SIGNATURE: error: select_item must return Void and take Game, Int
# FIELD: field.rl:6:30: error: expected an Int or BInt field named id on the element of the path
# MISSING: missing.rl:5:13: error: unbound UI index "y" in GamePick. Available indices: x
# MISSING-NEXT: Item -> OnClick<GamePick, Y>
# DUP: duplicate.rl:3:13: error: duplicate UI index binding "x"
# INLINE: inline.rl:3:13: error: unbound UI index "y" in GamePick. Available indices: x
# NESTED: nested.rl:5:13: error: unbound UI index "y" in GamePick
# NAMED: error: use a path capture, as in for<I> Game.units[I], instead of a named Index

#--- base.rl
import ui.inspect
using X = Index<"x">
using Y = Index<"y">
using Item = Label<Text{}>
@classes
act play() -> Game:
    frm values : Int[3]
    act pick(Int position)
    act confirm(Float answer)

fun inspect_ui() -> Int:
    let game : Game
    resolve_scene(game)
    return 0

#--- missing.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3, X, Item>>
map events:
    Item -> OnClick<GamePick, Y>

#--- arity.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<GamePick, X, X>

#--- wrong.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<GameConfirm, X>

#--- owner.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<Item, X>

#--- duplicate.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3, X, X, Item>>

#--- inline.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3, X, WithEvents<Item, OnClick<GamePick, Y>>>>

#--- signature.rl
import base
fun select_item(Game game, Bool flag):
    return
map to_scene:
    Game -> Field<"values", Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<Callback<select_item>, X>

#--- field.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<GamePick, Get<X, "id">>

#--- nested.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3, X, Item>>
map events:
    Item -> OnClick<GamePick, Add<Constant<2>, Y>>
