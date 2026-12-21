# RUN: split-file %s %t
# RUN: not rlc %t/missing.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=MISSING
# RUN: not rlc %t/arity.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=ARITY
# RUN: not rlc %t/wrong.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=WRONG
# RUN: not rlc %t/owner.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=OWNER
# RUN: not rlc %t/duplicate.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=DUP
# RUN: not rlc %t/inline.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=INLINE
# RUN: not rlc %t/signature.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=SIGNATURE
# RUN: not rlc %t/field.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=FIELD
# RUN: not rlc %t/nested.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=NESTED
# FIELD: field.rl:5:13: error: expected an Int or BInt field named id on x
# NESTED: nested.rl:5:13: error: unbound UI index "y" in GamePick
# SIGNATURE: error: select_item must return Void and take Game, Int
# MISSING: missing.rl:5:13: error: unbound UI index "y" in GamePick. Available indices: x
# MISSING-NEXT: Item -> OnClick<GamePick, Y>
# ARITY: arity.rl:5:13: error: GamePick expects 1 UI binding, received 2
# ARITY-NEXT: Item -> OnClick<GamePick, X, X>
# WRONG: wrong.rl:5:13: error: UI index requires an Int or BInt action argument
# OWNER: owner.rl:5:13: error: UI action cannot be applied to this game
# DUP: duplicate.rl:3:13: error: duplicate UI index binding "x"
# INLINE: inline.rl:3:13: error: unbound UI index "y" in GamePick. Available indices: x

#--- base.rl
import ui.scene
using X = Index<"x">
using Y = Index<"y">
using Item = Label<Text{}>
@classes
act play() -> Game:
    frm values : Int[3]
    act pick(Int position)
    act confirm(Bool answer)

#--- missing.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3, X, Item>>
map events:
    Item -> OnClick<GamePick, Y>

#--- arity.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3, X, Item>>
map events:
    Item -> OnClick<GamePick, X, X>

#--- wrong.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3, X, Item>>
map events:
    Item -> OnClick<GameConfirm, X>

#--- owner.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3, X, Item>>
map events:
    Item -> OnClick<Item, X>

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
    Game -> Field<"values", Grid<3, X, Item>>
map events:
    Item -> OnClick<Callback<select_item>, X>

#--- field.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3, X, Item>>
map events:
    Item -> OnClick<GamePick, Get<X, "id">>

#--- nested.rl
import base
map to_scene:
    Game -> Field<"values", Grid<3, X, Item>>
map events:
    Item -> OnClick<GamePick, Add<Constant<2>, Y>>
