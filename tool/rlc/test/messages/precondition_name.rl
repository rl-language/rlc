# RUN: split-file %s %t
# RUN: not rlc %t/action.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=ACTION
# RUN: not rlc %t/method.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=METHOD
# RUN: not rlc %t/template.rl -i %stdlib -o %t.out 2>&1 | FileCheck %s --check-prefix=TEMPLATE
# RUN: rlc %t/different.rl -i %stdlib -g -o %t.out
# RUN: %t.out%exeext
# UNSUPPORTED: interpret

# A precondition is a function too, so nothing else can have its name.

#--- action.rl
cls Board:
    Int torches

# ACTION: action.rl:5:1: error: Function can_torch has the name and the arguments of the precondition of torch
fun can_torch(Board b) -> Bool:
    return b.torches > 5

# ACTION: action.rl:9:1: remark: torch is defined here.
act torch(ctx Board b) -> Torch:
    act burn() { b.torches > 0 }

fun main() -> Int:
    let b : Board
    if can torch(b):
        return 0
    return 1

#--- method.rl
cls Board:
    Int torches

    fun light(Int amount) { amount > 0 }:
        self.torches = amount

    # METHOD: method.rl:8:5: error: Function can_light has the name
    fun can_light(Int amount) -> Bool:
        return amount > 5

fun main() -> Int:
    let b : Board
    b.light(1)
    return 0

#--- template.rl
# TEMPLATE: template.rl:2:1: error: Function can_light has the name
fun can_light(Int amount) -> Bool:
    return amount > 5

fun<T> light(T amount) { true }:
    return

fun main() -> Int:
    light(3)
    if can_light(3):
        return 1
    return 0

#--- different.rl
# without a precondition, or with other arguments, there is no such function
fun can_light(Int amount) -> Bool:
    return amount > 5

fun light(Int amount):
    return

fun can_burn(Int amount) -> Bool:
    return amount > 5

fun burn(Bool all) { all }:
    return

fun main() -> Int:
    if can_light(3) or can_burn(3):
        return 1
    if can light(3) and can burn(true) and !(can burn(false)):
        return 0
    return 2
