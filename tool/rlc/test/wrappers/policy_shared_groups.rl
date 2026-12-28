# RUN: split-file %s %t
# RUN: rlc %t/game.rl --entry=learn -i %stdlib --python -o %t/wrapper.py
# RUN: rlc %t/game.rl --entry=learn -i %stdlib --shared --pylib --pyrlc-lib=%pyrlc_lib -O2 -o %t/lib%sharedext
# RUN: python %t/check.py %pyscript

#--- game.rl
import action

act child() -> Child:
    actions:
        act pick(Bool b)
        act skip()
    act finish()

# Both waits on child offer the same choices, so they share tables.
@classes
act play() -> Game:
    subaction* first = child()
    subaction* second = child()
    act stop()

fun get_num_players() -> Int:
    return 1

fun get_current_player(Game g) -> Int:
    return 0

fun score(Game g, Int player) -> Float:
    return 0.0

#--- check.py
import sys
sys.path.insert(0, sys.argv[1])
import wrapper
from rlc import Program

program = Program(wrapper)
tables = program.policy_tables
# Three distinct groups plus the empty table of a completed game.
assert sorted(tables) == [-1, 0, 1, 2], sorted(tables)

def names(state):
    return [str(action).split()[0] for action in state.actions]

def step(state, name):
    for action in state.actions:
        if str(action).split()[0] == name:
            state.step(action)
            return
    raise AssertionError(name + " is not offered")

state = program.start()
choose = state._active_table
assert choose is tables[0]
assert names(state) == ["pick", "pick", "skip"], names(state)
step(state, "skip")
assert state._active_table is tables[1]
assert names(state) == ["finish"]
step(state, "finish")
# The second wait reuses the first wait's table.
assert state._active_table is choose
step(state, "pick")
assert state._active_table is tables[1]
step(state, "finish")
assert state._active_table is tables[2]
assert names(state) == ["stop"]
step(state, "stop")
assert state.is_done()
assert state._active_table is tables[-1]
assert program.resumption_group(state.state.resume_index) == -1
assert program.resumption_group(0) == -1
