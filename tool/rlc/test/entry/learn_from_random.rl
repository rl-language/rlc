# A network trains on a game with actions that cannot be listed: it picks the bytes
# that from_random reads.
#
# RUN: rm -rf %t && split-file %s %t
# RUN: rlc %t/game.rl --entry=learn -i %stdlib --python -o %t/wrapper.py
# RUN: rlc %t/game.rl --entry=learn -i %stdlib --shared --pylib --pyrlc-lib=%pyrlc_lib -O2 -o %t/lib%sharedext
# RUN: python %t/check.py %pyscript
# RUN: python %pyscript/learn.py %t/game.rl --stdlib %stdlib --rlc rlc --total-steps 400 --envs 4 --steps-per-env 25 --lookahead-opponent-ratio 0.5 --eval-interval 2 --eval-games 4 --eval-lookahead --no-tensorboard -o %t/network | FileCheck %s --check-prefix=LEARN
# RUN: python %pyscript/learn.py %t/game.rl --stdlib %stdlib --rlc rlc --total-steps 600 --envs 4 --steps-per-env 25 --lookahead-opponent-ratio 0.5 --eval-interval 0 --resume %t/network --no-tensorboard -o %t/resumed | FileCheck %s --check-prefix=LEARN
# RUN: python %pyscript/play.py %t/game.rl --stdlib %stdlib --rlc rlc --print-scores %t/network | FileCheck %s --check-prefix=PLAY
# RUN: python %pyscript/probs.py %t/game.rl --stdlib %stdlib --rlc rlc %t/network | FileCheck %s --check-prefix=PROBS
# RUN: not python %pyscript/learn.py %t/unknown.rl --stdlib %stdlib --rlc rlc --no-tensorboard -o %t/unknown 2>/dev/null | FileCheck %s --check-prefix=UNKNOWN
# UNSUPPORTED: interpret
#
# LEARN: illegal_actions=
# PLAY: roll {face: {{[0-5]}}}
# PLAY: # score:
# PROBS: with values made from bytes
# PROBS: final scores:
# UNKNOWN: GameMove.place is of type Int, which is not enumerable

#--- game.rl
import action

cls Below:
    Int limit

fun below(Int limit) -> Below:
    let result : Below
    result.limit = limit
    return result

fun is_valid(Below below, Game game, Int value) -> Bool:
    return value >= 0 and value < below.limit

fun from_random(Below below, Int out, Vector<Byte> random, Int index, Game game):
    out = parse_choice(300, random, index) % 6

cls Two:
    Int unused

fun two() -> Two:
    let result : Two
    return result

fun is_valid(Two two, Game game, Bool twice, Int a, Int b) -> Bool:
    return a != b and a >= 0 and a < 3 and b >= 0 and b < 3

# it does not know the other place, so the two can be the same
fun from_random(Two two, Int out, Vector<Byte> random, Int index, Game game):
    out = parse_choice(3, random, index)

@classes
act play() -> Game:
    frm turns = 0
    frm points : Int[2]
    points[0] = 0
    points[1] = 0
    while turns != 6:
        act roll(Int face) {below(6)}
        actions:
            act rest()
            # nothing is legal in the first turn
            act move_to(Int place) {below(turns * 6)}
                points[turns % 2] = points[turns % 2] + place
            act swap(Bool twice, Int a, Int b) {two()}
                points[turns % 2] = points[turns % 2] + 1
        turns = turns + 1

fun get_current_player(Game g) -> Int:
    if g.is_done():
        return -4
    if can g.rest():
        return g.turns % 2
    return -1

fun score(Game g, Int player_id) -> Float:
    return float(g.points[player_id] - g.points[1 - player_id])

fun get_num_players() -> Int:
    return 2

#--- check.py
import sys
sys.path.insert(0, sys.argv[1])
import wrapper
import numpy as np
from rlc import Program
from ml.ppo.env import BYTE_VALUES, GameEnv, GameSpec

program = Program(wrapper)
env = GameEnv(program, seed=1)
spec = env.spec
# roll. Then rest, move_to, swap twice and swap once. Then the bytes
assert spec.group_sizes == (1, 4, BYTE_VALUES), spec
# an Int takes 8 bytes, and one more picks the validator
assert (spec.byte_actions, spec.max_bytes) == (4, 18), spec
assert GameSpec.from_dict(spec.to_dict()) == spec
assert env.observe(0).shape == (spec.feature_size,)

# the die was rolled already
assert env.current_player() == 0 and env.group() == 1
assert np.flatnonzero(env.mask()).tolist() == [0, 1, 2, 3]
assert env.describe(0) == "rest {}"

# move_to reads two bytes, and only the second one ends it. Nothing is legal now
before = env.observe(0)
for attempt in range(7):
    assert env.pick(1) is None
    assert env.group() == 2 and env.mask().sum() == BYTE_VALUES
    making = env.observe(0)
    assert (making != before).sum() == 1
    assert env.pick(0) is None and env.is_making()
    # the byte 0 can be told from no byte
    assert (env.observe(0) != making).sum() == 1
    assert env.describe(5) == "byte 1 is 5"
    assert env.pick(3) is None and not env.is_making()
    assert env.illegal == attempt + 1
    assert (env.observe(0) == before).all()
# after eight in a row the game goes on with a random action
env.pick(1), env.pick(0)
action = env.pick(3)
assert action is not None and program.module.can_apply(action, env.state.state)
env.apply(action)
assert env.state.state.turns == 1 and env.current_player() == 1

# the bytes are the most significant first, and those above 127 are not negative
env.pick(1), env.pick(0)
assert str(env.pick(203)) == "move_to {place: 5}"
env.pick(1), env.pick(1)
assert str(env.pick(10)) == "move_to {place: 2}"

# the listed argument of swap is a choice of its own
names = []
for index in (2, 3):
    env.pick(index), env.pick(2)
    names.append(str(env.pick(1)))
assert sorted(names) == ["swap {twice: false, a: 2, b: 1}", "swap {twice: true, a: 2, b: 1}"], names

# random players finish games
for game in range(20):
    env.reset()
    while not env.is_done():
        env.step(env.random_index())
assert env.illegal < env.made

# a saved game continues in the same way, also in the middle of an action. The seed
# is another one, so all that is random comes from what was saved
def move(env):
    if env.is_done():
        env.reset()
    env.step(env.random_index())

env.reset()
stops = set()
for step in range(300):
    copy = GameEnv(program, seed=99)
    copy.restore(env.initial_rng, list(env.moves))
    stops.add(env.is_making())
    for later in range(12):
        assert env.moves == copy.moves and str(env.state) == str(copy.state)
        assert env.is_done() or (env.observe(0) == copy.observe(0)).all()
        # random_index is not part of a saved game
        copy.rng.bit_generator.state = env.rng.bit_generator.state
        move(env), move(copy)
assert stops == {True, False}

#--- unknown.rl
import action

@classes
act play() -> Game:
    act move(Int place)

fun score(Game g, Int player_id) -> Float:
    return 0.0
