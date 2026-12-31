# RUN: split-file %s %t
#
# The tools that look for legal actions, with validators that have from_random.
# RUN: rlc %t/numbers.rl -i %stdlib --interpret=show 2>/dev/null | FileCheck %s --check-prefix=SHOW
# RUN: printf 'move 1\nquit\n' > %t/commands.txt
# RUN: rlc %t/numbers.rl -i %stdlib --interpret=play_ui < %t/commands.txt 2>/dev/null | FileCheck %s --check-prefix=PLAY
# RUN: rlc %t/unknown.rl -i %stdlib --interpret=show 2>/dev/null | FileCheck %s --check-prefix=UNKNOWN
# RUN: python %pyscript/solve.py %t/numbers.rl --stdlib %stdlib --rlc rlc --iterations 5 2>/dev/null | FileCheck %s --check-prefix=RANDOM
# RUN: python %pyscript/solve.py %t/wrong.rl --stdlib %stdlib --rlc rlc 2>/dev/null | FileCheck %s --check-prefix=WRONG
# RUN: not python %pyscript/solve.py %t/unknown.rl --stdlib %stdlib --rlc rlc 2>/dev/null | FileCheck %s --check-prefix=REFUSED
#
# RUN: printf aabbccaacbabcabbcaabcbacbabc > %t/bytes
# RUN: rlc %t/numbers.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui -o %t/numbers%exeext
# RUN: not %t/numbers%exeext %t/bytes 2>&1 | FileCheck %s --check-prefix=MISSING
# RUN: rlc %t/clickable.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui --fuzz-print=actions -o %t/clickable%exeext
# RUN: %t/clickable%exeext %t/bytes 2>&1 | FileCheck %s --check-prefix=CLICKED
# RUN: rlc %t/clickable.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui --fuzz-print=clicks -o %t/clicks%exeext
# RUN: %t/clicks%exeext %t/bytes 2>/dev/null > %t/clicks.txt
# RUN: rlc %t/clickable.rl -i %stdlib --interpret=play_ui < %t/clicks.txt 2>/dev/null | FileCheck %s --check-prefix=REPLAY
# RUN: rlc %t/unknown.rl -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui --fuzz-print=actions -o %t/unknown%exeext
# RUN: not %t/unknown%exeext %t/bytes 2>&1 | FileCheck %s --check-prefix=STOPS
# UNSUPPORTED: interpret

# An Int cannot be listed, but the validator produces it. The other actions are listed.
# SHOW: Button "Rest"
# SHOW: legal, but nothing to click (there may be others):
# SHOW-NEXT: move [[NUMBER:[0-9]+]]: GameMoveTo {place: {{[123]}}}
# SHOW-NEXT: GameMoveTo {place: {{[123]}}}
# SHOW-NEXT: GameMoveTo {place: {{[123]}}}
# SHOW-NOT: move

# After a move the actions are looked for again.
# PLAY: move 1: GameMoveTo {place: [[PLACE:[123]]]}
# PLAY: position: Label "[[PLACE]]"
# PLAY: legal, but nothing to click (there may be others):

# Nothing produces the Int, so it says which action it does not know about.
# UNKNOWN: Button "Rest"
# UNKNOWN: GameMoveTo.place is of type Int, which is not enumerable
# UNKNOWN-NOT: nothing to click

# RANDOM: # game 0
# RANDOM: move_to {place: {{[0-9]+}}}
# RANDOM: # game 4

# from_random gives only illegal places, so all of the actions are listed.
# WRONG: # game 0
# WRONG-NEXT: move_to {place: 777}

# REFUSED: GameMoveTo.place is of type Int, which is not enumerable
# REFUSED: Invalid actions

# The fuzz mode ui says that no click plays the Int.
# MISSING: # nothing to click for GameMoveTo {place: {{[123]}}}

# Nothing produces the Int, so it does not start.
# STOPS-NOT: rest
# STOPS: GameMoveTo.place is of type Int, which is not enumerable
# STOPS-NOT: rest
# STOPS: these actions cannot be listed

# With a click it plays it, and what it prints can be played again.
# CLICKED-NOT: nothing to click
# CLICKED: move_to {place: 1}
# REPLAY: moves: Label "1"
# REPLAY: moves: Label "2"
# REPLAY: moves: Label "3"
# REPLAY: moves: Label "4"
# REPLAY: moves: Label "5"
# REPLAY: the game is over

#--- numbers.rl
import action
import ui.interface

cls Reach:
    Int start

fun reach_of(Int start) -> Reach:
    let reach : Reach
    reach.start = start
    return reach

fun is_valid(Reach reach, Game frame, Int place) -> Bool:
    return place > reach.start and place <= reach.start + 3

fun from_random(Reach reach, Int out, Vector<Byte> random, Int index, Game game):
    out = reach.start + 1 + parse_choice(3, random, index)

@classes
act play() -> Game:
    frm position = 0
    frm moves = 0
    while moves != 6:
        actions:
            act move_to(Int place) {reach_of(position)}
                assert(place > position and place <= position + 3, "an illegal move")
                position = place
            act rest()
        moves = moves + 1

map to_scene:
    Game -> Column<ActionButtons<GameRest>, Field<Game.position>>

#--- unknown.rl
import action
import ui.interface

cls Any:
    Int unused

fun any() -> Any:
    let result : Any
    return result

fun is_valid(Any any, Game frame, Int place) -> Bool:
    return true

@classes
act play() -> Game:
    frm position = 0
    actions:
        act move_to(Int place) {any()}
            position = place
        act rest()

map to_scene:
    Game -> Column<ActionButtons<GameRest>, Field<Game.position>>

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

#--- clickable.rl
import action
import ui.interface

cls Only:
    Int place

fun only(Int place) -> Only:
    let result : Only
    result.place = place
    return result

fun is_valid(Only only, Game frame, Int place) -> Bool:
    return place == only.place

fun from_random(Only only, Int out, Vector<Byte> random, Int index, Game game):
    out = only.place

@classes
act play() -> Game:
    frm moves = 0
    while moves != 6:
        actions:
            act move_to(Int place) {only(1)}
            act rest()
        moves = moves + 1

map to_scene:
    Game -> Column<ActionButtons<GameRest>, ActionButtons<GameMoveTo>, Field<Game.moves>>

map argument:
    GameMoveTo.place -> Constant<1>
