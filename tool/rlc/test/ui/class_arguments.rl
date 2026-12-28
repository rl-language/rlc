# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: python %S/classes_drive.py %pyscript %s %stdlib . --random 200 --coverage 60 | FileCheck %s --check-prefix=PLAY
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# Actions whose arguments are classes receive the numbers inside them. The
# models stand in units, and the functions that place them take the number of
# the unit too. A click on a square moves or deploys, whichever is legal.
# class_arguments_canvas.rl drives the same interface in the browser.
import ui.scene
import action

cls Position:
    BInt<0, 4> x
    LinearlyDistributedInt<0, 3> y

cls UnitID:
    BInt<0, 2> id

# a class of classes, with a Bool
cls Order:
    UnitID unit
    Position to
    Bool fast

cls Unit:
    BInt<0, 3>[2] models

# a field with the name of a method
cls Tally:
    Int score

    fun score(Int points):
        self.score = self.score + points

cls Pixel:
    Int x
    Int y

@classes
act play() -> Game:
    frm squares : BInt<0, 3>[4][3]
    frm units : Unit[2]
    frm deployed = 0
    frm tally : Tally
    frm left = 1000
    while left != 0:
        left = left - 1
        actions:
            act deploy_at(Position where) { deployed % 2 == 0, squares[where.y.value][where.x.value] == 0 }
                squares[where.y.value][where.x.value] = 1
                deployed = deployed + 1
            act move_to(Position where) { deployed % 2 == 1, squares[where.y.value][where.x.value] != 2 }
                squares[where.y.value][where.x.value].value = (squares[where.y.value][where.x.value].value + 1) % 3
                deployed = deployed + 1
            act hit(UnitID source, BInt<0, 2> model) { units[source.id.value].models[model.value] != 2 }
                units[source.id.value].models[model.value] = units[source.id.value].models[model.value].value + 1
            act rally(UnitID unit) { units[unit.id.value].models[0].value + units[unit.id.value].models[1].value != 0 }
                units[unit.id.value].models[0] = 0
                units[unit.id.value].models[1] = 0
            act command(Order order) { order.unit.id == 1, order.to.x == 3, order.to.y == 2 }
                tally.score(1)

fun model_at(Game game, Int unit, Int model) -> Pixel:
    let pixel : Pixel
    pixel.x = 310 + (100 * unit) + (45 * model)
    pixel.y = 40
    return pixel

# from the side of the viewer
fun wound_at(Game game, Int unit, Int model, Int viewer) -> Pixel:
    let pixel = model_at(game, unit, model)
    pixel.y = 110 + (30 * model)
    return pixel

fun spot_at(Game game, Int x, Int y) -> Pixel:
    let pixel : Pixel
    pixel.x = 12 + (70 * x)
    pixel.y = 12 + (70 * y)
    return pixel

using Marks = Switch<Square<Style{text: "0"}>, Square<Style{text: "1"}>, Square<Style{text: "2"}>>

map argument:
    UnitID -> Selected<"unit">
    GameCommand.order.unit -> Constant<1>
    GameCommand.order.to.x -> Constant<3>
    GameCommand.order.to.y -> Constant<2>

map to_scene:
    # the units are placed at the right of the squares, above the buttons
    Game -> Layers<
        Column<
            Field<Game.squares, Grid2D>,
            Row<Button<"Unit 0", OnClick<Select<"unit">, Constant<0>>>, Button<"Unit 1", OnClick<Select<"unit">, Constant<1>>>, ActionButtons<GameCommand, GameRally>, Field<Game.tally, Field<Tally.score, Label<Text{prefix: "score "}>>>>
        >,
        ActionSpotsAt<GameDeployAt, spot_at, Ring<Circle{radius: 8}>>,
        Field<Game.units>
    >
    Game.squares[Int][Int] -> Marks
    Game.units -> Layers<PlacedAt<unit_at, Field<Unit.models>>, PlacedAt<unit_at, Labelled>>
    Unit.models -> EveryIndex<PlacedAt<model_at, Marks>>

fun unit_at(Game game, Int unit) -> Pixel:
    let pixel : Pixel
    return pixel

using Wounds = Label<Text{prefix: "w "}>
using Labelled = Field<Unit.models, EveryIndex<PlacedAt<wound_at, Wounds>>>

fun is_clickable(Wounds kind):
    return

map simulation_events:
    for<X, Y> Game.squares[Y][X] -> FirstLegal<OnClick<GameMoveTo, X, Y>, OnClick<GameDeployAt, X, Y>>
    for<U, M> Game.units[U].models[M] -> OnClick<GameHit, U, M>

# CHECK-LABEL: class SquaresSwitch(Switch):
# CHECK: buttons = (1,)
# CHECK: def click0(self, state, button):
# CHECK: where_x = self.indices[1]
# CHECK-NEXT: if not 0 <= where_x < 4:
# CHECK: where_y = self.indices[0]
# CHECK-NEXT: if not 0 <= where_y < 3:
# CHECK: action = state.module.GameMoveTo()
# CHECK-NEXT: action.where.x.value = where_x
# CHECK-NEXT: action.where.y.value = where_y
# CHECK: def click1(self, state, button):
# CHECK: action = state.module.GameDeployAt()
# CHECK: return self.first_legal(state, self.click0(state, button), self.click1(state, button))

# CHECK-LABEL: class CommandNoButton(Button):
# CHECK: order_unit_id = 1
# CHECK: order_to_x = 3
# CHECK: order_to_y = 2
# CHECK: order_fast = 0
# CHECK: action.order.unit.id.value = order_unit_id
# CHECK-NEXT: action.order.to.x.value = order_to_x
# CHECK-NEXT: action.order.to.y.value = order_to_y
# CHECK-NEXT: action.order.fast = order_fast != 0
# CHECK-LABEL: class RallyButton(Button):
# CHECK: unit_id = selected(state, "unit")

# CHECK-LABEL: class DeployAtSpot(Spot):
# CHECK: return pixel(state, "spot_at", self.choices[0], self.choices[1])
# CHECK: values = [range(0, 4), range(0, 3)]

# CHECK: return pixel(state, "model_at", self.indices[0], i)
# CHECK: return pixel(state, "unit_at", i)
# CHECK: return pixel(state, "wound_at", self.indices[0], i, state.viewer)

# PLAY: targets 37
# PLAY-NOT: FAIL
# PLAY: random clicks 200
# PLAY-NOT: FAIL
# PLAY: coverage 60
# PLAY-NOT: FAIL
