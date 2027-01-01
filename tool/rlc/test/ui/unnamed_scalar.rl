# RUN: rlc %s -i %S/.. -i %stdlib --interpret=show | FileCheck %s --check-prefix=SHOW
# RUN: rlc %s -i %S/.. -i %stdlib --interpret=pygame -o %t.py
# RUN: FileCheck %s --input-file %t.py --check-prefix=PYTHON
# RUN: rlc %s -i %S/.. -i %stdlib --interpret=canvas -o %t.mjs
# RUN: FileCheck %s --input-file %t.mjs --check-prefix=CANVAS

import tic_tac_toe
import ui.drawable

map to_scene -> Drawable:
    Game.board.playerTurn -> Unnamed
    Game.board.slots -> Grid<3>
    Game -> Unnamed

# SHOW: slots: Titled "slots: "
# SHOW: playerTurn: Label "false"
# PYTHON: ("slots", BoardSlotsTitled, ""),
# PYTHON-NEXT: ("playerTurn", Label, "playerTurn"),
# CANVAS: ["slots", BoardSlotsTitled, ""],
# CANVAS-NEXT: ["playerTurn", Label, "playerTurn"],
