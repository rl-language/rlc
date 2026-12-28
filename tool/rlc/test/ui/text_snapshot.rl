# RUN: rlc %s -i %stdlib --interpret=snapshot -o %t
# RUN: FileCheck %s --input-file %t
# UNSUPPORTED: interpret

import ui.text

cls Counter:
    Int count

map to_scene:
    Counter -> Field<Counter.count, Label<Text{prefix: "Count: "}>>

fun snapshot() -> String:
    let counter : Counter
    counter.count = 7
    return render_text(counter)

# CHECK: Count: 7
