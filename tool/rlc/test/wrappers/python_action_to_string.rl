# RUN: split-file %s %t
# RUN: rlc %t/game.rl --entry=learn -i %stdlib --python -o %t/wrapper.py
# RUN: rlc %t/game.rl --entry=learn -i %stdlib --shared --pylib --pyrlc-lib=%pyrlc_lib -o %t/lib%sharedext
# RUN: python %t/check.py

# The actions python builds on their own can be printed, as those of the table.

#--- game.rl
import action

enum Pace:
    slow
    fast

@classes
act play() -> Game:
    act choose_pace(Pace p)
    act finish()

fun get_num_players() -> Int:
    return 1

fun get_current_player(Game g) -> Int:
    return 0

fun score(Game g, Int player) -> Float:
    return 0.0

#--- check.py
import ctypes
import wrapper

action = wrapper.GameChoosePace()
action.p.value = 1
assert str(action) == "{p: fast}", str(action)
string = wrapper.to_string(action)
assert ctypes.cast(string.get(0), ctypes.c_char_p).value == b"{p: fast}"
assert str(wrapper.GameFinish()) == "{}"

wrapped = wrapper.AnyGameAction()
wrapped.assign(action)
assert str(wrapped) == "choose_pace {p: fast}", str(wrapped)

try:
    wrapper.to_string(object())
except TypeError as error:
    assert str(error) == "to_string invoked with incorrect argument types", error
else:
    assert False
