# --export-only leaves only the functions with the given names callable, with
# their preconditions and what the values they take need. --interpret-output
# interprets a function while the program is compiled, which can ask for more
# with export_always, and is not compiled itself.
# RUN: rlc %s -i %stdlib --compile -O2 -o %t.all.o
# RUN: nm %t.all.o | FileCheck %s --check-prefix=ALL
# RUN: rlc %s -i %stdlib --compile -O2 --interpret=write --interpret-output=%t.txt --export-only=score,bot_* -o %t.o
# RUN: nm %t.o | FileCheck %s
# RUN: nm %t.o | FileCheck %s --check-prefix=GONE
# RUN: FileCheck %s --check-prefix=TEXT --input-file %t.txt
# RUN: rlc %s -i %stdlib --interpret=write --interpret-output=%t.txt --export-only=bot_* -o %t.exe
# RUN: %t.exe
# RUN: not rlc %s -i %stdlib --compile --export-only=scores -o %t.no.o 2>&1 | FileCheck %s --check-prefix=MISSING
# RUN: not rlc %s -i %stdlib --compile --interpret=fails --interpret-output=%t.txt -o %t.no.o 2>&1 | FileCheck %s --check-prefix=FAILS
# RUN: not rlc %s -i %stdlib --compile --interpret-output=%t.txt -o %t.no.o 2>&1 | FileCheck %s --check-prefix=NEEDS
# UNSUPPORTED: interpret, system-windows

# On a Mac the names of symbols start with one more underscore.

import string
import export

# ALL-DAG: T {{_?}}rl_helper__int64_t_r_int64_t
# ALL-DAG: T {{_?}}rl_nobody__r_int64_t
# ALL-DAG: T {{_?}}rl_write__r_String

# CHECK-DAG: T {{_?}}rl_bot_first__Position_r_int64_t
# CHECK-DAG: T {{_?}}rl_can_score__Position_r_bool
# CHECK-DAG: T {{_?}}rl_m_drop__Position
# CHECK-DAG: T {{_?}}rl_m_init__Position
# CHECK-DAG: T {{_?}}rl_asked__int64_t_r_int64_t
# CHECK-DAG: T {{_?}}rl_score__Position_r_int64_t

# GONE-NOT: T {{_?}}rl_helper
# GONE-NOT: rl_nobody
# GONE-NOT: rl_write
# GONE-NOT: rl_fails
# GONE-NOT: T {{_?}}rl_m_init__Other

# TEXT: asked

# MISSING: cannot export scores: the program has no function with this name
# FAILS: fails returned 3 while it was interpreted, so the program is not compiled
# NEEDS: --interpret-output needs --interpret=name

cls Position:
    String name
    Int points

cls Other:
    String name

fun helper(Int x) -> Int:
    return x * 3

fun score(Position position) -> Int {position.points > 0}:
    return helper(position.points)

fun bot_first(Position position) -> Int:
    let other : Other
    other.name = position.name
    return other.name.size()

fun asked(Int x) -> Int:
    return x + 1

fun nobody() -> Int:
    return 7

fun write() -> String:
    export_always("asked")
    return "asked"s

fun fails() -> Int:
    return 3

fun main() -> Int:
    let position : Position
    position.points = 4
    if score(position) != 12:
        return 1
    return bot_first(position)
