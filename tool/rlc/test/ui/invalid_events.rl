# RUN: split-file %s %t
# RUN: not rlc %t/missing.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=MISSING
# RUN: not rlc %t/arity.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=ARITY
# RUN: not rlc %t/wrong.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=WRONG
# RUN: not rlc %t/owner.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=OWNER
# RUN: not rlc %t/duplicate.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=DUP
# MISSING: error: unbound UI index in event
# ARITY: error: wrong number of UI bindings for action
# WRONG: error: UI index requires an Int or BInt action argument
# OWNER: error: UI action cannot be applied to this game
# DUP: error: duplicate UI index binding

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
