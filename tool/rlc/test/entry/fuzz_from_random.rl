# RUN: split-file %s %t
#
# The mode legal, with validators that have from_random and an input that is always the same.
# RUN: rlc %t/walk.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-print=actions -o %t/walk%exeext
# RUN: %t/walk%exeext %t/input.txt 2>/dev/null | FileCheck %s --check-prefix=WALK
# RUN: rlc %t/numbers.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-print=actions -o %t/numbers%exeext
# RUN: %t/numbers%exeext %t/input.txt 2>/dev/null | FileCheck %s --check-prefix=NUMBERS
# RUN: rlc %t/wrong.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-print=actions -o %t/wrong%exeext
# RUN: %t/wrong%exeext %t/input.txt 2>/dev/null | FileCheck %s --check-prefix=WRONG
# RUN: rlc %t/stuck.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib -o %t/stuck%exeext
# RUN: not %t/stuck%exeext %t/input.txt 2>&1 | FileCheck %s --check-prefix=STUCK
# RUN: rlc %t/two.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-print=actions -o %t/two%exeext
# RUN: %t/two%exeext %t/input.txt 2>/dev/null | FileCheck %s --check-prefix=TWO
# RUN: rlc %t/listed.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib -o %t/listed%exeext
# RUN: not %t/listed%exeext %t/input.txt 2>&1 | FileCheck %s --check-prefix=LISTED
# UNSUPPORTED: interpret

# The validator finds the place, and the function check asserts that it is legal.
# WALK-NOT: no from_random
# WALK: move_to {unit: {{[01]}}, place: {{[0-9]+}}}
# WALK-NOT: no from_random

# An Int cannot be listed, but the validator produces it.
# NUMBERS: pick {n: 100{{[0-9]}}}

# from_random gives only illegal places, so all of the actions are listed.
# WRONG: no from_random found this action:
# WRONG-NEXT: move_to {place: 777}

# STUCK: no action is legal, but the game is not over

# Each of the two validators accepts what the other produces.
# TWO: pick {n: {{100[0-9]|200[0-9]}}}

# The other argument of the action still has to be listed.
# LISTED: GamePick.count is of type Int, which is not enumerable
# LISTED: these actions cannot be listed

#--- input.txt
0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ
#--- walk.rl
import action

cls Reach:
    Int start

fun reach_of(Int start) -> Reach:
    let reach : Reach
    reach.start = start
    return reach

fun is_valid(Reach reach, Game frame, BInt<0, 2> unit, BInt<0, 1000> place) -> Bool:
    return place.value > reach.start and place.value <= reach.start + 3

fun from_random(Reach reach, BInt<0, 1000> out, Vector<Byte> random, Int index, Game game):
    out = reach.start + 1 + parse_choice(3, random, index)

@classes
act play() -> Game:
    frm position = 500
    frm moves = 0
    while moves != 4:
        act move_to(BInt<0, 2> unit, frm BInt<0, 1000> place) {reach_of(position)}
        position = place.value
        moves = moves + 1

fun check(Game game):
    assert(game.position >= 500 + game.moves and game.position <= 500 + game.moves * 3, "an illegal move")

#--- numbers.rl
import action

cls Near:
    Int start

fun near(Int start) -> Near:
    let result : Near
    result.start = start
    return result

fun is_valid(Near near, Game frame, Int n) -> Bool:
    return n >= near.start and n < near.start + 10

fun from_random(Near near, Int out, Vector<Byte> random, Int index, Game game):
    out = near.start + parse_choice(10, random, index)

@classes
act play() -> Game:
    act pick(Int n) {near(1000)}

#--- wrong.rl
import action

cls Exact:
    Int place

fun exact(Int place) -> Exact:
    let result : Exact
    result.place = place
    return result

fun is_valid(Exact exact, Game frame, BInt<0, 1000> place) -> Bool:
    return place.value == exact.place

fun from_random(Exact exact, BInt<0, 1000> out, Vector<Byte> random, Int index, Game game):
    out = 5

@classes
act play() -> Game:
    act move_to(BInt<0, 1000> place) {exact(777)}

#--- stuck.rl
import action

cls Never:
    Int place

fun is_valid(Never never, Game frame, BInt<0, 1000> place) -> Bool:
    return false

fun from_random(Never never, BInt<0, 1000> out, Vector<Byte> random, Int index, Game game):
    out = 5

fun never() -> Never:
    let result : Never
    return result

@classes
act play() -> Game:
    act move_to(BInt<0, 1000> place) {never()}

#--- two.rl
import action

cls Low:
    Int start

cls High:
    Int start

fun low() -> Low:
    let result : Low
    result.start = 1000
    return result

fun high() -> High:
    let result : High
    result.start = 2000
    return result

fun is_valid(Low low, Game frame, Int n) -> Bool:
    return n >= 1000 and n < 3000

fun is_valid(High high, Game frame, Int n) -> Bool:
    return n >= 1000 and n < 3000

fun from_random(Low low, Int out, Vector<Byte> random, Int index, Game game):
    out = low.start + parse_choice(10, random, index)

fun from_random(High high, Int out, Vector<Byte> random, Int index, Game game):
    out = high.start + parse_choice(10, random, index)

@classes
act play() -> Game:
    act pick(Int n) {low(), high()}

#--- listed.rl
import action

cls Near:
    Int start

fun near() -> Near:
    let result : Near
    return result

fun is_valid(Near near, Game frame, BInt<0, 9> place, Int count) -> Bool:
    return true

fun from_random(Near near, BInt<0, 9> out, Vector<Byte> random, Int index, Game game):
    out = 5

@classes
act play() -> Game:
    act pick(BInt<0, 9> place, Int count) {near()}
