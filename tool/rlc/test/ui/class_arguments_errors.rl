# RUN: split-file %s %t
# RUN: not rlc %t/list.rl %stdlib/ui/pygame_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=LIST
# RUN: not rlc %t/float.rl %stdlib/ui/pygame_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=FLOAT
# RUN: not rlc %t/arity.rl %stdlib/ui/pygame_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=ARITY
# RUN: not rlc %t/rule.rl %stdlib/ui/pygame_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=RULE
# RUN: not rlc %t/two.rl %stdlib/ui/pygame_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=TWO
# RUN: not rlc %t/after.rl -i %stdlib -i %S --interpret=inspect_ui -o %t.out 2>&1 | FileCheck %s --check-prefix=AFTER
# RUN: rlc %t/first.rl -i %stdlib -i %S --interpret=inspect_ui -o %t.out
# UNSUPPORTED: interpret

# Mistakes in the clicks that give arguments of a class, and in FirstLegal.
# LIST: list.rl:3:13: error: UI index requires an Int, BInt, Bool or enum action argument, or a class of them, but cards is a Hand
# FLOAT: float.rl:3:13: error: UI index requires an Int, BInt, Bool or enum action argument, or a class of them, but aim.angle is a Float
# ARITY: arity.rl:3:13: error: GameMoveTo expects 2 UI bindings, received 1
# RULE: rule.rl:3:13: error: a rule of argument for Position, an argument of GameMoveTo, gives one number but it has 2. Write a rule for each of its fields
# TWO: two.rl:3:13: error: ActionButtons can choose the value of one argument only, say with a rule of argument where where.y of GameMoveTo comes from
# AFTER: after.rl:3:13: error: duplicate event for the same mouse button

#--- base.rl
import scene_targets
import action
import collections.vector
cls Position:
    BInt<0, 4> x
    BInt<0, 3> y
cls Hand:
    Vector<Int> cards
cls Aim:
    Float angle
@classes
act play() -> Game:
    act move_to(Position where)
    act discard(Hand cards)
    act shoot(Aim aim)
    act finish()

fun inspect_ui() -> Int:
    let game : Game
    let targets = resolve_scene(game)
    assert(targets.size() == 1, "expected one target")
    assert(targets.get(0).clicks.size() == 3, "expected three clicks")
    assert(!targets.get(0).clicks.get(0).alternative, "the first click has none before it")
    assert(targets.get(0).clicks.get(1).alternative, "the second comes after the first")
    assert(!targets.get(0).clicks.get(2).alternative, "the right button has one click")
    return 0

#--- list.rl
import base
map to_scene:
    Game -> Button<"a", OnClick<GameDiscard, Constant<0>>>

#--- float.rl
import base
map to_scene:
    Game -> Button<"a", OnClick<GameShoot, Constant<0>>>

#--- arity.rl
import base
map to_scene:
    Game -> Button<"a", OnClick<GameMoveTo, Constant<0>>>

#--- rule.rl
import base
map to_scene:
    Game -> ActionButtons<GameMoveTo>
map argument:
    Position -> Constant<0>

#--- two.rl
import base
map to_scene:
    Game -> ActionButtons<GameMoveTo>

#--- after.rl
import base
map to_scene:
    Game -> Button<"a", FirstLegal<OnClick<GameFinish>, OnClick<GameMoveTo, Constant<0>, Constant<0>>>, OnClick<GameFinish>>

#--- first.rl
import base
map to_scene:
    Game -> Button<"a", FirstLegal<OnClick<GameMoveTo, Constant<0>, Constant<0>>, OnClick<GameFinish>, OnRightClick<GameFinish>>>
