# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --check-prefix=CANVAS --input-file %t.mjs
# RUN: python %S/classes_drive.py %pyscript %s %stdlib . --random 30 --coverage 30 | FileCheck %s --check-prefix=PLAY
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# LegalButtons shows, of a button for each of a hundred places, those of the
# places that can be reached.
import ui.scene
import action

@classes
act play() -> Game:
    frm spot : BInt<0, 100>
    frm left = 1000
    while left != 0:
        left = left - 1
        act move(BInt<0, 100> to) { to.value - spot.value <= 2, spot.value - to.value <= 2, to.value != spot.value }
        spot = to

map to_scene:
    Game -> Column<NamedFields<Game.spot>, LegalButtons<GameMove>>

# CHECK: title = "Move 99"
# CHECK: (LegalRow):
# CANVAS: LegalRow,
# CANVAS: extends LegalRow {

# only the places 1 and 2 are at reach from 0
# PLAY: targets 2
# PLAY-NEXT: Move1Button 1
# PLAY-NEXT: Move2Button 1
# PLAY-NEXT: legal 2
# PLAY-NEXT: random clicks 30
# PLAY-NOT: refused
# PLAY: coverage 30
# PLAY-NOT: FAIL
