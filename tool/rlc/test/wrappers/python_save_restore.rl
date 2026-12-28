# RUN: rm -rf %t && split-file %s %t
# RUN: rlc %t/game.rl --entry=learn -i %stdlib --python -o %t/wrapper.py
# RUN: rlc %t/game.rl --entry=learn -i %stdlib --shared --pylib --pyrlc-lib=%pyrlc_lib -o %t/lib%sharedext
# RUN: python %t/check.py %pyscript %t
# RUN: python %pyscript/action.py %t/wrapper.py %t/first.log --output %t/first.bin
# RUN: python %pyscript/action.py %t/wrapper.py %t/second.log --load %t/first.bin | FileCheck %s
# RUN: python %pyscript/solve.py %t/wrapper.py --initial-state %t/state.txt | FileCheck %s --check-prefix=SOLVE

# A script and the commands can save a game and go on from there.

# CHECK: total: 5
# SOLVE: # game 0
# SOLVE-COUNT-2: add
# SOLVE-NOT: add

#--- game.rl
import action

@classes
act play() -> Game:
    frm total : BInt<0, 100>
    frm left : BInt<0, 5>
    frm amounts : Vector<BInt<0, 4>>
    # a list that is not empty when the game starts
    frm players : Vector<BInt<0, 4>>
    players.resize(2)
    left = 4
    while left != 0:
        act add(BInt<0, 4> amount) { amount != 0 }
        total = total.value + amount.value
        amounts.append(amount)
        left = left.value - 1

fun get_num_players() -> Int:
    return 1

fun get_current_player(Game g) -> Int:
    return 0

fun score(Game g, Int player) -> Float:
    return 0.0

#--- first.log
add {amount: 2}
add {amount: 1}

#--- second.log
add {amount: 2}

#--- check.py
import sys
from pathlib import Path

sys.path.insert(0, sys.argv[1])
from rlc import Program

here = Path(sys.argv[2])
program = Program(str(here / "wrapper.py"))


def played(*amounts):
    state = program.start()
    for amount in amounts:
        action = program.module.GameAdd()
        action.amount.value = amount
        state.step(action)
    return state


state = played(2, 1)
expected = str(state)
assert "total: 3" in expected, expected

data = state.as_byte_vector()
state.write_binary(str(here / "state.bin"))
(here / "state.txt").write_text(expected)
ways = {
    "load_byte_vector": lambda s: s.load_byte_vector(data),
    "load_string": lambda s: s.load_string(expected),
    "load_byte_vector_from_file": lambda s: s.load_byte_vector_from_file(str(here / "state.bin")),
    "load_string_from_file": lambda s: s.load_string_from_file(str(here / "state.txt")),
    "reset": lambda s: s.reset(path_to_binary_state=str(here / "state.bin")) is None,
}
for name, load in ways.items():
    other = played(3)
    version = other.version
    assert load(other), name
    assert str(other) == expected, name
    assert other.version > version, name
    # the restored game goes on, and shares nothing with the first
    other.step(other.legal_actions[0])
    assert str(other) != expected and str(state) == expected, name

# what is not a state changes nothing
other = played(3)
before, version = str(other), other.version
assert not other.load_string("not a state")
assert not other.load_byte_vector(data[:4])
assert str(other) == before and other.version == version
(here / "bad.bin").write_bytes(b"xy")
try:
    other.reset(path_to_binary_state=str(here / "bad.bin"))
except ValueError as error:
    assert "bad.bin" in str(error)
else:
    assert False, "a broken file was loaded"

# an action that is not legal is an error, and changes nothing
other = played(3)
before = str(other)
try:
    other.step(program.module.GameAdd())
except ValueError as error:
    assert "{amount: 0}" in str(error), error
else:
    assert False, "an illegal action was accepted"
assert str(other) == before
