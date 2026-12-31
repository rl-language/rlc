# RUN: split-file %s %t
# RUN: not rlc %t/missing.rl -o %t/out -i %stdlib 2>&1 | FileCheck %t/missing.rl
# RUN: not rlc %t/number.rl -o %t/out -i %stdlib 2>&1 | FileCheck %t/number.rl
# RUN: not rlc %t/local.rl -o %t/out -i %stdlib 2>&1 | FileCheck %t/local.rl
# RUN: not rlc %t/function.rl -o %t/out -i %stdlib 2>&1 | FileCheck %t/function.rl

#--- missing.rl
cls Reach:
    Int max

fun reach() -> Reach:
    let r : Reach
    return r

act play() -> Game:
    # CHECK: missing.rl:[[@LINE+1]]:{{.*}}error: A condition of an action must be a Bool, or a type for which there is a function is_valid(Reach, Game, Int) -> Bool
    act go(Int y) {y > 1, reach()}

#--- number.rl
act play() -> Game:
    # CHECK: number.rl:[[@LINE+1]]:{{.*}}error: A condition of an action must be a Bool, or a type for which there is a function is_valid(Int, Game, Int) -> Bool
    act go(Int y) {y}

#--- local.rl
cls Reach:
    Int max

fun is_valid(Reach r, Game frame, Int y) -> Bool:
    return y < r.max

fun reach(Int max) -> Reach:
    let r : Reach
    r.max = max
    return r

act play() -> Game:
    # CHECK: local.rl:[[@LINE+1]]:{{.*}}error: A variable used by a condition of an action must be declared as frm or ctx.
    let x = 3
    act go(Int y) {reach(x)}

#--- function.rl
cls Reach:
    Int max

fun reach() -> Reach:
    let r : Reach
    return r

# the conditions of functions are only Bool
# CHECK: function.rl:[[@LINE+1]]:{{.*}}error: A condition of a function must be a Bool, not Reach
fun go(Int y) {reach()}:
    return
