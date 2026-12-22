# RUN: split-file %s %t
# RUN: rlc %t/main.rl -o %t/a -i %stdlib 2>&1 | FileCheck %s
# RUN: %t/a%exeext
# RUN: rlc %t/main.rl -i %stdlib --interpret 2>&1 | FileCheck %s
# RUN: rlc %t/main.rl --format -i %stdlib 2>/dev/null > %t/once.rl
# RUN: FileCheck %s --check-prefix=FORMAT --input-file %t/once.rl
# RUN: rlc %t/once.rl --format -i %stdlib 2>/dev/null | diff %t/once.rl -
# RUN: not rlc %t/unknown.rl -i %stdlib --type-checked --print-ir-on-failure=false -o %t/out 2>&1 | FileCheck %s --check-prefix=UNKNOWN
# RUN: not rlc %t/pattern.rl -i %stdlib --type-checked --print-ir-on-failure=false -o %t/out 2>&1 | FileCheck %s --check-prefix=PATTERN
# RUN: not rlc %t/field.rl -i %stdlib --type-checked --print-ir-on-failure=false -o %t/out 2>&1 | FileCheck %s --check-prefix=FIELD
# RUN: not rlc %t/frame.rl -i %stdlib --type-checked --print-ir-on-failure=false -o %t/out 2>&1 | FileCheck %s --check-prefix=FRAME
# RUN: not rlc %t/duplicate.rl -i %stdlib --type-checked --print-ir-on-failure=false -o %t/out 2>&1 | FileCheck %s --check-prefix=DUPLICATE
# UNSUPPORTED: interpret

# Using declarations and the patterns of maps can name the types generated
# by actions. They are resolved after actions are type checked, so what is
# type checked before, as class fields and actions, cannot use them.

# UNKNOWN-NOT: Panel
# UNKNOWN: unknown.rl:4:7: error: No known type named GameSchoot
# UNKNOWN-NOT: Panel
# PATTERN: pattern.rl:3:5: error: No known type named GameSchoot
# FIELD: field.rl:3:1: error: Shot cannot be used here because it refers to GameShoot, which is not known until actions are type checked
# FIELD: field.rl:2:7: remark: Declared here
# FRAME: frame.rl:7:19: error: History cannot be used here because it refers to InnerFoo, which is not known until actions are type checked
# DUPLICATE: Multiple definitions of compile time function input

#--- game.rl
import action
import collections.vector

cls<Items...> Row:
    Items items...

cls<StringLiteral Name> Selected:
    Bool unused

using Unit = BInt<0, 27>

@classes
act play() -> Game:
    actions:
        act turn(Unit unit, Bool fast)
        act shoot(Unit unit, Unit target)
        act pass_turn()

#--- main.rl
import game

# Panel is declared before the alias it uses
# FORMAT: using Panel = Row<Orders, Int>
using Panel = Row<Orders, Int>
using Orders = Row<GameShoot, GamePassTurn>
using Every = AnyGameAction
using Wrapped = wrap(GameShoot)

fun wrap(type T) -> type:
    return Row<T>

# an alias as a pattern, an action, and a field of an action
using Pass = GamePassTurn
map input:
    for<T> T -> Float
    Unit -> Selected<"unit">
    # FORMAT: GameShoot.target -> Bool
    GameShoot.target -> Bool
    GameTurn -> Int
    Pass -> Byte

map inputs:
    for<A> A -> Row<input(field_paths(Path<A>))...>

# every rule waits for the actions
map only_actions:
    GameShoot -> Float
    GamePassTurn -> Int

fun twice(type T) -> type:
    return Row<only_actions(T), only_actions(T)>

fun target_of(Orders orders) -> Int:
    return orders.items_0.target.value

fun main() -> Int:
    # CHECK: remark: Row<Row<GameShoot, GamePassTurn>, Int>
    static_print(type Panel)
    # CHECK: remark: Row<GameShoot>
    static_print(type Wrapped)
    # CHECK: remark: Row<Selected<"unit">, Bool>
    static_print(type inputs(GameShoot))
    # CHECK: remark: Row<Selected<"unit">, Float>
    static_print(type inputs(GameTurn))
    # CHECK: remark: Int
    static_print(type input(GameTurn))
    # CHECK: remark: Byte
    static_print(type input(GamePassTurn))
    # CHECK: remark: Row<Float, Float>
    static_print(type twice(GameShoot))
    let orders : Orders
    orders.items_0.target.value = 4
    let every : Every
    every = orders.items_0
    if !(every is GameShoot):
        return 1
    return target_of(orders) - 4

#--- unknown.rl
import game

using Panel = Row<Shot>
using Shot = GameSchoot

#--- pattern.rl
import game
map input:
    GameSchoot -> Float

#--- field.rl
import game
using Shot = GameShoot
cls Holder:
    Shot shot

#--- frame.rl
import action
@classes
act inner() -> Inner:
    act foo(Int x)
using History = InnerFoo
act outer() -> Outer:
    frm history : History
    act bar(Int x)

#--- duplicate.rl
import game
using Shot = GameShoot
map input:
    GameShoot -> Float
    Shot -> Int
