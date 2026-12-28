# RUN: rlc %s -i %stdlib --interpret=show | FileCheck %s --check-prefix=SHOW
# RUN: rlc %s -i %stdlib --interpret=pygame -o %t.py
# RUN: FileCheck %s --input-file %t.py --check-prefix=PYTHON
# RUN: python %S/classes_drive.py %pyscript %s %stdlib %S --random 30 --coverage 30
# RUN: rlc %s -i %stdlib --interpret=canvas -o %t.mjs
# RUN: FileCheck %s --input-file %t.mjs --check-prefix=CANVAS

# A variable of several types shows what it holds now, with the rule of that
# type. The rule for the place wins, also when the class around it has none.
import ui.scene
import action
import none

cls Unit:
    BInt<0, 5> health

cls Door:
    Bool open
    BInt<0, 3>[2] locks

using Lock = Switch<Square<Style{text: "a"}>, Square<Style{text: "b"}>, Square<Style{text: "c"}>>

map to_scene:
    Unit -> Row<Square<Style{text: "U"}>, Field<Unit.health>>
    BInt<0, 3> -> Lock
    Game.ruled -> Square<Style{text: "R"}>

map simulation_events:
    Game.ruled -> OnClick<GameNext>
    for<I> Door.locks[I] -> OnClick<GameTurn, I>

@classes
act play() -> Game:
    frm target : Unit | Door | Nothing
    frm ruled : Int | Bool
    frm missing : Int | Nothing
    let unit : Unit
    unit.health = 4
    target = unit
    let nothing : Nothing
    missing = nothing
    while true:
        actions:
            act next()
                let is_unit = target is Unit
                if is_unit:
                    let door : Door
                    target = door
                else:
                    let again : Unit
                    target = again
            act turn(BInt<0, 2> lock) {target is Door}
                if target is Door:
                    target.locks[lock.value].value = (target.locks[lock.value].value + 1) % 3

# SHOW: Game: Fields
# SHOW-NEXT: target.Unit: Titled "target: " > CurrentValue > Row
# SHOW: Square "U"
# SHOW-NEXT: health.value: Label "4"
# SHOW-NEXT: ruled: Titled "ruled: " > Square "R" {{.*}}GameNext {}
# SHOW-NEXT: Titled "missing: "{{$}}

# PYTHON: class TargetCurrentValue(CurrentValue):
# PYTHON-NEXT: children = [
# PYTHON-NEXT: UnitRow, ""
# PYTHON-NEXT: DoorFields, ""
# PYTHON-NEXT: Unseen, ""

# CANVAS: class TargetCurrentValue extends CurrentValue {
