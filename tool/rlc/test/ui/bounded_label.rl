# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --input-file %t.py
# RUN: rlc %s %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs
# RUN: FileCheck %s --input-file %t.mjs
# UNSUPPORTED: interpret

import ui.scene
import bounded_arg

@classes
act play() -> Game:
    frm shots : BInt<0, 6>
    frm score : Int
    act finish()

fun remaining(BInt<0, 6> shots) -> Int:
    return 5 - shots.value

map to_scene:
    Game -> Column<
        Field<"shots", Label<Text{prefix: "Shots: ", suffix: "/5"}>>,
        Field<"shots", Label<Text{}>>,
        Field<"shots", Label<Text{method: "remaining"}>>,
        Field<"score", Label<Text{prefix: "Score: "}>>
    >

# CHECK: return "Shots: " + as_text(value.value) + "/5"
# CHECK: return "" + as_text(value.value) + ""
# CHECK: return "" + as_text(value.remaining())
# CHECK: return "Score: " + as_text(value) + ""
