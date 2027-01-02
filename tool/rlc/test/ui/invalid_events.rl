# RUN: split-file %s %t
# RUN: not rlc %t/arity.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=ARITY
# RUN: not rlc %t/wrong.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=WRONG
# RUN: not rlc %t/owner.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=OWNER
# RUN: not rlc %t/signature.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=SIGNATURE
# RUN: not rlc %t/field.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=FIELD
# RUN: not rlc %t/call.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=CALL
# RUN: not rlc %t/added.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=ADDED
# RUN: not rlc %t/values.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=VALUES
# RUN: not rlc %t/no_input.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=NO-INPUT
# RUN: not rlc %t/two.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=TWO
# RUN: not rlc %t/names.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=NAMES
# RUN: not rlc %t/no_field.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=NO-FIELD
# RUN: not rlc %t/kind.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=KIND
# RUN: not rlc %t/shown.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=SHOWN
# RUN: not rlc %t/handler.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=HANDLER
# RUN: not rlc %t/given.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=GIVEN
# RUN: not rlc %t/argument.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=ARGUMENT
# RUN: not rlc %t/element.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=ELEMENT
# RUN: not rlc %t/hover.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=HOVER
# RUN: not rlc %t/index.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=INDEX
# RUN: not rlc %t/switch.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=SWITCH
# RUN: not rlc %t/switch_int.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=SWITCH-INT
# RUN: not rlc %t/stacked.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=STACKED
# RUN: not rlc %t/text.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=NO-TARGET
# RUN: not rlc %t/text.rl -i %stdlib --interpret=show 2>&1 | FileCheck %s --check-prefix=NO-TARGET
# RUN: not rlc %t/text.rl -i %stdlib --interpret=play_ui 2>&1 | FileCheck %s --check-prefix=NO-TARGET
# RUN: not rlc %t/empty.rl -i %stdlib --interpret=pygame -o %t.py 2>&1 | FileCheck %s --check-prefix=EMPTY
# RUN: not rlc %t/empty.rl -i %stdlib --interpret=canvas -o %t.mjs 2>&1 | FileCheck %s --check-prefix=EMPTY
# RUN: not rlc %t/empty.rl -i %stdlib --interpret=show 2>&1 | FileCheck %s --check-prefix=EMPTY
# RUN: not rlc %t/empty.rl -i %stdlib --interpret=play_ui 2>&1 | FileCheck %s --check-prefix=EMPTY
# RUN: rlc %t/unseen.rl -i %stdlib --interpret=show | FileCheck %s --check-prefix=UNSEEN
# RUN: rlc %t/only_show.rl -i %stdlib --interpret=show | FileCheck %s --check-prefix=ONLY-SHOW
# UNSUPPORTED: interpret

# Mistakes in the events of a scene.
# ARITY: arity.rl:6:30: error: GamePick expects 1 UI binding, received 2
# ARITY-NEXT: for<X> Game.values[X] -> OnClick<GamePick, X, X>
# WRONG: wrong.rl:6:30: error: UI index requires an Int, BInt, Bool or enum action argument
# OWNER: owner.rl:6:30: error: UI action cannot be applied to this game
# SIGNATURE: error: select_item must return an action and take Game, Int
# FIELD: field.rl:6:5: error: no field 'id' on Int
# CALL: call.rl:8:30: error: slot_of must return Int and take Game, Int
# ADDED: added.rl:8:30: error: Selected and Call cannot be added to other arguments
# VALUES: values.rl:6:30: error: OwnValue is the value of a button, so it must be alone in a rule of argument
# NO-INPUT: no_input.rl:3:13: error: say with a rule of argument where position of GamePick comes from, since its type has no list of values
# TWO: two.rl:3:13: error: ActionButtons can choose the value of one argument only, say with a rule of argument where row of GameMark comes from
# NAMES: names.rl:6:13: error: fast of GameRun has 2 values, but its Titles has 3 names
# NO-FIELD: no_field.rl:{{.*}}: error: no field 'valuez' on Game
# KIND: kind.rl:3:5: error: Circle is not a Drawable, so it cannot be an argument of Column
# SHOWN: shown.rl:3:13: error: Circle is not a Drawable, so to_scene cannot give it
# HANDLER: handler.rl:3:5: error: Label<Text{}> is not an Event, so it cannot be an argument of Button
# GIVEN: given.rl:6:30: error: Unseen is not an Event, so simulation_events cannot give it
# ARGUMENT: argument.rl:3:5: error: Unseen is not a UIValue, so it cannot be an argument of OnClick
# ELEMENT: element.rl:3:5: error: OnClick<GamePick> is not a Drawable, so it cannot be an argument of Grid
# HOVER: hover.rl:3:5: error: GamePick is not a Select, so it cannot be an argument of OnHover
# INDEX: index.rl:5:5: error: Position is not a PathIndex, so it cannot be an argument of Get
# STACKED: stacked.rl:3:5: error: Label<Text{}> is not a Placement, so it cannot be an argument of Stacked
# NO-TARGET: text.rl:6:30: error: no clickable target for simulation events on Int
# EMPTY: empty.rl:9:19: error: an empty Caption has no width, so it cannot be clicked
# UNSEEN: Switch > Square "X"{{.*}}target 0: GamePick
# ONLY-SHOW: Knob {{.*}}target 0: GamePick
# SWITCH: error: this Switch has 1 widget, but BInt<0, 2> has 2 values
# SWITCH-INT: error: Switch needs a BInt or an enum to choose a widget, not Int

#--- base.rl
import ui.scene
using Item = Label<Text{}>
@classes
act play() -> Game:
    frm values : Int[3]
    act pick(Int position)
    act confirm(Float answer)
    act mark(BInt<0, 3> column, BInt<0, 3> row)
    act run(Bool fast)

#--- arity.rl
import base
map to_scene:
    Game -> Field<Game.values, Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<GamePick, X, X>

#--- wrong.rl
import base
map to_scene:
    Game -> Field<Game.values, Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<GameConfirm, X>

#--- owner.rl
import base
map to_scene:
    Game -> Field<Game.values, Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<Item, X>

#--- signature.rl
import base
fun select_item(Game game, Bool flag):
    return
map to_scene:
    Game -> Field<Game.values, Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<ActionFrom<select_item>, X>

#--- field.rl
import base
map to_scene:
    Game -> Field<Game.values, Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<GamePick, Get<X, Int.id>>

#--- call.rl
import base
fun slot_of(Game game, Int slot) -> Bool:
    return true
map to_scene:
    Game -> Field<Game.values, Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<GamePick, Call<slot_of, X>>

#--- added.rl
import base
fun slot_of(Game game, Int slot) -> Int:
    return slot
map to_scene:
    Game -> Field<Game.values, Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<GamePick, Add<Call<slot_of, X>, Constant<1>>>

#--- values.rl
import base
map to_scene:
    Game -> Field<Game.values, Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> OnClick<GamePick, OwnValue>

#--- no_input.rl
import base
map to_scene:
    Game -> ActionButtons<GamePick>

#--- two.rl
import base
map to_scene:
    Game -> ActionButtons<GameMark>

#--- names.rl
import base
map value_titles:
    GameRun.fast -> Titles<["no", "yes", "maybe"]>

map to_scene:
    Game -> ActionButtons<GameRun>

#--- no_field.rl
import base
map to_scene:
    Game -> NamedFields<Game.valuez>

#--- kind.rl
import base
map to_scene:
    Game -> Column<Item, Circle>

#--- shown.rl
import base
map to_scene:
    Game -> Circle

#--- handler.rl
import base
map to_scene:
    Game -> Button<"a", Item>

#--- given.rl
import base
map to_scene:
    Game -> Field<Game.values, Grid<3>>
    Game.values[Int] -> Button<"value">
map simulation_events:
    for<X> Game.values[X] -> Unseen

#--- argument.rl
import base
map to_scene:
    Game -> Button<"a", OnClick<GamePick, Unseen>>

#--- element.rl
import base
map to_scene:
    Game -> Field<Game.values, Grid<3, OnClick<GamePick>>>

#--- hover.rl
import base
map to_scene:
    Game -> WithEvents<Item, OnHover<GamePick, Constant<1>>>

#--- index.rl
import base
cls Position:
    Bool unused
map to_scene:
    Game -> Button<"a", OnClick<GamePick, Get<Position, Int.id>>>

#--- stacked.rl
import base
map to_scene:
    Int[3] -> Stacked<Item>

#--- switch.rl
import ui.scene
@classes
act play() -> Game:
    frm few : BInt<0, 2>
    act pick(Int position)
map to_scene:
    Game -> Field<Game.few, Switch<Caption<"zero">>>

#--- switch_int.rl
import base
map to_scene:
    Game -> Field<Game.values, List<Switch<Caption<"zero">>>>

#--- text.rl
import base
map to_scene:
    Game -> Field<Game.values, Grid<3>>
    Game.values[Int] -> Item
map simulation_events:
    for<X> Game.values[X] -> OnClick<GamePick, X>

#--- empty.rl
import ui.scene
@classes
act play() -> Game:
    frm few : BInt<0, 2>
    few = 1
    act pick(BInt<0, 2> position)
map to_scene:
    Game -> Field<Game.few>
    BInt<0, 2> -> WithSizes<Sizes{font: 30}, Switch<Caption<"">, Square<Style{text: "X"}>>>
map simulation_events:
    Game.few -> OnClick<GamePick, Constant<1>>

#--- unseen.rl
import ui.scene
@classes
act play() -> Game:
    frm few : BInt<0, 2>
    few = 1
    act pick(BInt<0, 2> position)
map to_scene:
    Game -> Field<Game.few>
    BInt<0, 2> -> WithSizes<Sizes{font: 30}, Switch<Unseen, Square<Style{text: "X"}>>>
map simulation_events:
    Game.few -> OnClick<GamePick, Constant<1>>

#--- only_show.rl
import ui.scene
import ui.screen
cls Knob:
    Bool unused
fun _is_drawable(Knob kind):
    return
fun _is_clickable(Knob kind):
    return
fun<G, A, V, C, P> show(Screen<A> screen, G game, Knob widget, V value, C path, P pending) -> Bool:
    screen.size(20, 20)
    return true
@classes
act play() -> Game:
    frm few : BInt<0, 2>
    few = 1
    act pick(BInt<0, 2> position)
map to_scene:
    Game -> Field<Game.few>
    BInt<0, 2> -> Knob
map simulation_events:
    Game.few -> OnClick<GamePick, Constant<1>>
