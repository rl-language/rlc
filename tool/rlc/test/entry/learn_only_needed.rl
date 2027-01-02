# The functions that look for the arguments of an action are compiled only for the
# actions with a validator that has from_random. They would make a library larger and
# slower to compile.
#
# RUN: rm -rf %t && split-file %s %t
# RUN: rlc %t/one.rl --entry=learn -i %stdlib --ir -o %t/one.ll
# RUN: FileCheck %s --check-prefix=ONE < %t/one.ll
# RUN: FileCheck %s --check-prefix=OTHERS < %t/one.ll
# RUN: rlc %t/none.rl --entry=learn -i %stdlib --ir -o %t/none.ll
# RUN: FileCheck %s --check-prefix=NONE < %t/none.ll
# RUN: FileCheck %s --check-prefix=CLEAN --implicit-check-not=rl_get_enumeration_errors --implicit-check-not=rl__observation_tensor_warnings --implicit-check-not=rl_partial_enumeration_errors < %t/none.ll
# UNSUPPORTED: interpret
#
# Python still calls these even when there are no diagnostics to produce.
# CLEAN-DAG: define {{.*}}@rl_emit_observation_tensor_warnings__Game
# CLEAN-DAG: define {{.*}}@rl_print_enumeration_errors__AnyGameAction
# CLEAN-DAG: define {{.*}}@rl_print_partial_enumeration_errors__AnyGameAction
# OTHERS-NOT: define {{.*}}@rl_get_enumeration_errors_impl__Game{{Rest|Walk}}_
# OTHERS-NOT: define {{.*}}@rl_partial_enumeration_errors__
# ONE-DAG: define {{.*}}@rl__ask_validators__{{.*}}GameJump_
# ONE-DAG: define {{.*}}@rl_enumerate_partially__GameJump_
# ONE-DAG: define {{.*}}@rl_complete_action__GameJump_
# OTHERS-NOT: define {{.*}}@rl{{_+}}{{ask_validators|enumerate_partially|complete_action|can_complete|missing_errors}}_{{.*}}Game{{Rest|Walk}}_
#
# NONE-NOT: define {{.*}}@rl{{_+}}{{ask_validators|enumerate_partially|enumerate_with|complete_action|complete_with|can_complete|missing_errors|errors_of|fill_partial_choices}}__
# NONE-NOT: define {{.*}}@rl_get_enumeration_errors__Game
# NONE: define {{.*}}@rl_make_from_bytes__
# NONE-NOT: define {{.*}}@rl{{_+}}{{ask_validators|enumerate_partially|enumerate_with|complete_action|complete_with|can_complete|missing_errors|errors_of|fill_partial_choices}}__

#--- one.rl
import action

cls Near:
    Int limit

fun near(Int limit) -> Near:
    let result : Near
    result.limit = limit
    return result

fun is_valid(Near near, Game game, Int place) -> Bool:
    return place >= 0 and place < near.limit

fun from_random(Near near, Int out, Vector<Byte> random, Int index, Game game):
    out = parse_choice(near.limit, random, index)

cls Even:
    Int unused

fun even() -> Even:
    let result : Even
    return result

fun is_valid(Even even, Game game, BInt<0, 4> steps) -> Bool:
    return steps.value % 2 == 0

@classes
act play() -> Game:
    actions:
        act jump(Int place) {near(3)}
        act walk(BInt<0, 4> steps) {even()}
        act rest()

fun score(Game g, Int player_id) -> Float:
    return 0.0

#--- none.rl
import action

@classes
act play() -> Game:
    actions:
        act walk(BInt<0, 4> steps)
        act rest()

fun score(Game g, Int player_id) -> Float:
    return 0.0
