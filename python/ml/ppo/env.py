"""
A thin wrapper around one compiled Rulebook game, shaped for multi-agent
training.

The wrapper exposes decision points rather than environment steps. Chance
moves (player -1) are resolved with uniform random actions inside the
wrapper, so a caller only ever sees a finished game or a seat that has to
choose. Observations are written from the point of view of a given seat, and
a one-hot of that seat is appended so a single network can play every seat.
Actions are indexes into the policy table of the active resumption group.
"""

import ctypes
import hashlib
from pathlib import Path
from dataclasses import dataclass

import numpy as np

from ml.env import current_player_function, get_num_players, score_function

def game_identity(program):
    """Include both the generated interface and the compiled game logic."""
    path = getattr(program, "module_path", None)
    if not path:
        return None
    wrapper = Path(path)
    digest = hashlib.sha256(program.action.encode())
    for file in [wrapper, *(wrapper.with_name("lib." + ext) for ext in ("so", "dll", "dylib"))]:
        if file.is_file():
            digest.update(hashlib.sha256(file.read_bytes()).digest())
    return digest.hexdigest()


CHANCE_PLAYER = -1
MIN_HIDDEN = 256


@dataclass(frozen=True)
class GameSpec:
    """Static facts about a game that a network needs to be built."""

    obs_size: int
    num_players: int
    group_sizes: tuple

    @property
    def max_actions(self) -> int:
        return max(self.group_sizes) if self.group_sizes else 0

    @property
    def num_groups(self) -> int:
        return len(self.group_sizes)

    @property
    def feature_size(self) -> int:
        # Keep at least one input so games without observations still build.
        return max(self.obs_size + (self.num_players if self.num_players > 1 else 0), 1)

    @property
    def default_hidden(self) -> int:
        """
        Width of the hidden layers when none is given: no narrower than the
        observation, so it is never compressed before the network learns
        what matters, and no narrower than the largest policy table. Small
        games still get MIN_HIDDEN units: narrower networks learned
        tic-tac-toe much worse.
        """
        return max(self.feature_size, self.max_actions, MIN_HIDDEN)

    def to_dict(self) -> dict:
        return {
            "obs_size": self.obs_size,
            "num_players": self.num_players,
            "group_sizes": list(self.group_sizes),
        }

    @staticmethod
    def from_dict(d) -> "GameSpec":
        return GameSpec(d["obs_size"], d["num_players"], tuple(d["group_sizes"]))

    @staticmethod
    def from_program(program) -> "GameSpec":
        module = program.module
        tables = program.policy_tables
        sizes = tuple(len(tables[i].actions) for i in range(len(tables) - 1))
        return GameSpec(
            obs_size=module.observation_tensor_size(program.types.Game()),
            num_players=get_num_players(module),
            group_sizes=sizes,
        )


class GameEnv:
    def __init__(self, program, seed=None, auto_chance=True):
        self.program = program
        self.auto_chance = auto_chance
        self.module = program.module
        self.spec = GameSpec.from_program(program)
        self.rng = np.random.default_rng(seed)
        self.state = program.start()

        module = self.module
        self._current_player_fn = current_player_function(module)
        self._score_fn = score_function(module)
        self._to_obs = program.types.function(
            "rl_to_observation_tensor__{game}_int64_t_VectorTdoubleT"
        )
        self._obs_vector = module.VectorTdoubleT()
        self._obs_vector.resize(self.spec.obs_size)
        self._mask_view = np.ctypeslib.as_array(
            self.state.valid_action_vector.get(0), shape=(self.spec.max_actions,)
        )
        self.length = 0
        self.reset()

    # ---- game status -------------------------------------------------------

    def reset(self):
        self.initial_rng = self.rng.bit_generator.state
        self.moves = []
        self.state.reset()
        self.length = 0
        self.resolve_chance()

    def restore(self, initial_rng, moves):
        # Native states can own pointers. Replay the current episode instead
        # of persisting raw memory, including chance draws during reset.
        self.rng.bit_generator.state = initial_rng
        self.reset()
        for move in moves:
            self.step(move)

    def is_done(self) -> bool:
        return self.state.state.resume_index == -1

    def current_player(self) -> int:
        if self._current_player_fn is None:
            return 0
        return int(self._current_player_fn(self.state.state))

    def group(self) -> int:
        return self.program.resumption_group(self.state.state.resume_index)

    def score(self, player: int) -> float:
        return self.score_of(self.state.state, player)

    def score_of(self, state, player: int) -> float:
        """Score of a game state other than the current one."""
        if self._score_fn is None:
            value = state.score
        else:
            value = self._score_fn(state, player)
        return float(value if isinstance(value, (int, float)) else value.value)

    def player_of(self, state) -> int:
        if state.resume_index == -1:
            return -4
        if self._current_player_fn is None:
            return 0
        return int(self._current_player_fn(state))

    def table_of(self, state):
        """Policy table of the group a game state waits on."""
        return self.program.policy_tables[
            self.program.resumption_group(state.resume_index)
        ].actions

    def child(self, state, action):
        """A copy of a game state with one action applied."""
        copy = state.clone()
        self.module.apply(action, copy)
        return copy

    def scores(self) -> np.ndarray:
        return np.array(
            [self.score(p) for p in range(self.spec.num_players)], dtype=np.float64
        )

    # ---- observations ------------------------------------------------------

    def observe(self, player: int) -> np.ndarray:
        spec = self.spec
        out = np.zeros(spec.feature_size, dtype=np.float32)
        if spec.obs_size > 0:
            self._to_obs(self.state.state, player, self._obs_vector)
            out[: spec.obs_size] = np.ctypeslib.as_array(
                self._obs_vector.get(0), shape=(spec.obs_size,)
            )
        if spec.num_players > 1:
            out[spec.obs_size + player] = 1.0
        return out

    def mask(self) -> np.ndarray:
        """Valid moves of the active group, padded to the largest group."""
        self._mask_view.fill(0)
        if not self.is_done():
            self.state.update_valid_actions()
        return self._mask_view.astype(bool)

    def legal_indices(self) -> np.ndarray:
        return np.flatnonzero(self.mask())

    # ---- transitions -------------------------------------------------------

    def step(self, index: int):
        action = self.state.actions[index]
        assert self.module.can_apply(
            action, self.state.state
        ), f"the policy picked an invalid action: {index}"
        self.module.apply(action, self.state.state)
        self.moves.append(int(index))
        self.length += 1
        self.resolve_chance()

    def random_index(self) -> int:
        legal = self.legal_indices()
        assert len(legal) != 0, "a game that is not over has no valid actions"
        return int(legal[self.rng.integers(len(legal))])

    def is_chance(self) -> bool:
        return not self.is_done() and self.current_player() == CHANCE_PLAYER

    def resolve_chance(self):
        if not self.auto_chance:
            return
        while not self.is_done() and self.current_player() == CHANCE_PLAYER:
            index = self.random_index()
            self.module.apply(self.state.actions[index], self.state.state)

    def action(self, index: int):
        return self.state.actions[index]

    def print(self):
        self.state.print()

    def pretty_print(self):
        self.state.pretty_print()
