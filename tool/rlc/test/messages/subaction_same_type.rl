# RUN: rlc %s -o %t -i %stdlib --print-ir-on-failure=false 2>&1 --expect-fail | FileCheck %s

# CHECK: 11:5: error: subaction* cannot list two frames of the same type Child

act child() -> Child:
    act go()

act outer() -> Outer:
    frm first = child()
    frm second = child()
    subaction* first, second
