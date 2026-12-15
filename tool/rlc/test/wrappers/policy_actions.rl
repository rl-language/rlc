# RUN: split-file %s %t
# RUN: rlc %t/game.rl -i %stdlib --python -o %t/wrapper.py
# RUN: rlc %t/game.rl -i %stdlib --shared --pylib --pyrlc-lib=%pyrlc_lib -O2 -o %t/lib%sharedext
# RUN: python %t/check.py %pyscript

#--- game.rl
import learn

act child() -> Child:
    actions:
        act pick(Bool b) { b }
        act skip()
    act finish()

@classes
act play() -> Game:
    act begin()
    subaction* c = child()
    act end_game()

fun get_num_players() -> Int:
    return 2

fun get_current_player(Game g) -> Int:
    if can g.finish():
        return -1
    return 0

fun score(Game g, Int player) -> Float:
    if g.is_done():
        return 1.0
    return 0.0

#--- check.py
import sys
sys.path.insert(0, sys.argv[1])
import wrapper
from rlc import Program
from ml.env import SingleRLCEnvironment

program = Program(wrapper)
state = program.start()
assert state.num_actions == 3
assert len(state.actions) == 1
state.step(state.actions[0])
assert state.legal_actions_indicies == [0, 2]
game = SingleRLCEnvironment(program, solve_randomness=False)
other = SingleRLCEnvironment(program)
assert game.get_action_count() == 3
assert game.get_action_mask().tolist() == [1, 0, 0]
game.step(0)
assert game.get_action_mask().tolist() == [1, 0, 1]
assert other.get_action_mask().tolist() == [1, 0, 0]
game.step(2)
assert game.get_action_mask().tolist() == [1, 0, 0]
assert str(game.actions()[0]).startswith("finish")
game.step(0)
assert str(game.actions()[0]).startswith("end_game")
assert game.step(0) == 1.0
assert game.get_action_mask().tolist() == [0, 0, 0]
assert not game.is_done_for_everyone()
assert game.step(2) == 1.0
assert game.is_done_for_everyone()
game.reset()
assert str(game.actions()[0]).startswith("begin")
other.step(0)
other.step(0)
assert str(other.actions()[0]).startswith("end_game")

# The LLM sees local indices, including gaps for illegal choices.
from io import StringIO
from rlc import run_game

class Player:
    def chat(self, message, player_id):
        if "ACTION: INDEX" in message:
            assert "0: pick" in message and "2: skip" in message
            assert "1: pick" not in message
        return "ACTION: 2"

trace = StringIO()
list(run_game(Player(), program, "", StringIO(), trace))
assert [line.split()[0] for line in trace.getvalue().splitlines()] == [
    "begin", "skip", "finish", "end_game"
]

# Replay does not need to build the policy tables.
def unexpected_enumeration(*args):
    raise AssertionError("replay enumerated actions")

wrapper.enumerate = wrapper.policy_action_tables = unexpected_enumeration
replay_program = Program(wrapper)
replay = replay_program.start()
for line in trace.getvalue().splitlines():
    replay.step(replay_program.parse_action(line))
assert replay.is_done()
