"""
A thin wrapper around one compiled Rulebook game, shaped for multi-agent
training.

The wrapper exposes decision points rather than environment steps. Chance
moves (player -1) are resolved with uniform random actions inside the
wrapper, so a caller only ever sees a finished game or a seat that has to
choose. Observations are written from the point of view of a given seat, and
a one-hot of that seat is appended so a single network can play every seat.
Actions are indexes into the policy table of the active resumption group.

An action that cannot be listed, such as one that takes an Int, has one entry
after those of the policy table, if a validator has from_random. A seat that
picks it then picks the bytes that from_random reads, one decision for each, and
the action is applied after the last one. Those decisions have a group of their
own, with an entry for each value of a byte. The seat observes which action it
is making and the bytes that it picked so far.
"""

import ctypes
import hashlib
import random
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
BYTE_VALUES = 256
# whether the byte was picked, and its bits
BYTE_FEATURES = 9
# after as many illegal actions in a row a random legal one is played, so that a
# network that does not know better cannot stop the game
MAX_ILLEGAL_IN_A_ROW = 8


@dataclass(frozen=True)
class GameSpec:
    """Static facts about a game that a network needs to be built."""

    obs_size: int
    num_players: int
    # the last one is that of the bytes, if there are byte actions
    group_sizes: tuple
    byte_actions: int = 0  # in all the groups together
    max_bytes: int = 0  # that one of them reads

    @property
    def max_actions(self) -> int:
        return max(self.group_sizes) if self.group_sizes else 0

    @property
    def num_groups(self) -> int:
        return len(self.group_sizes)

    @property
    def feature_size(self) -> int:
        # Keep at least one input so games without observations still build.
        players = self.num_players if self.num_players > 1 else 0
        return max(self.obs_size + players + self.byte_feature_size, 1)

    @property
    def byte_feature_size(self) -> int:
        """The action that is being made, and its bytes."""
        return self.byte_actions + self.max_bytes * BYTE_FEATURES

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
            "byte_actions": self.byte_actions,
            "max_bytes": self.max_bytes,
        }

    @staticmethod
    def from_dict(d) -> "GameSpec":
        return GameSpec(
            d["obs_size"], d["num_players"], tuple(d["group_sizes"]),
            d.get("byte_actions", 0), d.get("max_bytes", 0),
        )

    @staticmethod
    def from_program(program) -> "GameSpec":
        module = program.module
        tables = program.policy_tables
        made = program.byte_actions
        sizes = tuple(
            len(tables[i].actions) + len(made[i]) for i in range(len(tables) - 1)
        )
        of_bytes = [action for actions in made.values() for action in actions]
        max_bytes = 0
        if of_bytes:
            sizes += (BYTE_VALUES,)
            start, validators = program.types.start(), program.types.AnyValidators()
            max_bytes = max(
                module.max_bytes_of_action(action, start, validators)
                for action in of_bytes
            )
        return GameSpec(
            obs_size=module.observation_tensor_size(program.types.Game()),
            num_players=get_num_players(module),
            group_sizes=sizes,
            byte_actions=len(of_bytes),
            max_bytes=max_bytes,
        )


class GameEnv:
    # the actions made from bytes, and how many of them were illegal
    made = 0
    illegal = 0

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
        listed = self.state.num_actions
        self._mask_view = np.ctypeslib.as_array(
            self.state.valid_action_vector.get(0), shape=(listed,)
        ) if listed else np.zeros(0, dtype=np.int8)
        # the position of the first byte action of each group among all of them
        self._first_byte_action = {}
        first = 0
        for group, actions in program.byte_actions.items():
            self._first_byte_action[group] = first
            first += len(actions)
        if self.spec.byte_actions:
            self._validators = program.types.AnyValidators()
            self._byte_vector = module.VectorTint8_tT()
            self._byte_vector.resize(self.spec.max_bytes)
        self.length = 0
        self.reset()

    # ---- game status -------------------------------------------------------

    def reset(self):
        self.initial_rng = self.rng.bit_generator.state
        if self.spec.byte_actions:
            # drawn from rng, so that initial_rng is enough to replay the game
            self.byte_rng = random.Random(int(self.rng.integers(1 << 62)))
        self.moves = []
        self.state.reset()
        self.length = 0
        self._illegal_in_a_row = 0
        self.forget()
        self.resolve_chance()

    def restore(self, initial_rng, moves):
        # Native states can own pointers. Replay the current episode instead
        # of persisting raw memory, including chance draws during reset.
        # The moves include the bytes and the illegal actions.
        self.rng.bit_generator.state = initial_rng
        self.reset()
        for move in moves:
            self.step(move)
        self.made = self.illegal = 0

    def is_done(self) -> bool:
        return self.state.state.resume_index == -1

    def current_player(self) -> int:
        if self._current_player_fn is None:
            return 0
        return int(self._current_player_fn(self.state.state))

    def forget(self):
        """Stops making an action. Whoever sets the state directly calls it."""
        # the position of the byte action in its group, and its bytes so far
        self._making = None
        self._bytes = []

    def is_making(self) -> bool:
        """Whether the seat is picking the bytes of an action."""
        return self._making is not None

    def group(self) -> int:
        if self._making is not None:
            return self.spec.num_groups - 1
        return self._game_group()

    def _game_group(self) -> int:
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
        if self._making is not None:
            at = spec.feature_size - spec.byte_feature_size
            out[at + self._first_byte_action[self._game_group()] + self._making] = 1.0
            at += spec.byte_actions
            for byte in self._bytes:
                out[at] = 1.0
                for bit in range(8):
                    out[at + 1 + bit] = (byte >> bit) & 1
                at += BYTE_FEATURES
        return out

    def mask(self) -> np.ndarray:
        """Valid moves of the active group, padded to the largest group. A byte
        action counts as one if there is a validator to ask, which can still find
        nothing legal."""
        if self._making is not None:
            mask = np.zeros(self.spec.max_actions, dtype=bool)
            mask[:BYTE_VALUES] = True
            return mask
        self._mask_view.fill(0)
        if not self.is_done() and self.state.actions:
            self.state.update_valid_actions()
        if not self.spec.byte_actions:
            return self._mask_view.astype(bool)
        mask = np.zeros(self.spec.max_actions, dtype=bool)
        mask[: len(self._mask_view)] = self._mask_view
        listed = len(self.state.actions)
        for i, action in enumerate(self._byte_actions()):
            mask[listed + i] = self.module.can_make_from_bytes(
                action, self.state.state, self._validators
            )
        return mask

    def _byte_actions(self):
        return self.program.byte_actions[self._game_group()]

    def legal_indices(self) -> np.ndarray:
        return np.flatnonzero(self.mask())

    # ---- transitions -------------------------------------------------------

    def pick(self, index: int):
        """Takes a decision of the seat, and returns the action to apply, or None
        when the same seat has to decide again: there are more bytes to pick, or
        they made an illegal action."""
        self.moves.append(int(index))
        self.length += 1
        if self._making is not None:
            self._bytes.append(index)
            return self._make_from_bytes()
        listed = self.state.actions
        if index >= len(listed):
            self._making = index - len(listed)
            return self._make_from_bytes()
        action = listed[index]
        assert self.module.can_apply(
            action, self.state.state
        ), f"the policy picked an invalid action: {index}"
        self._illegal_in_a_row = 0
        return action

    def _make_from_bytes(self):
        size = self.spec.max_bytes
        # those that are not picked yet are 0
        ctypes.memmove(self._byte_vector.get(0), bytes(self._bytes).ljust(size, b"\0"), size)
        action = self._byte_actions()[self._making].clone()
        read = self.module.make_from_bytes(
            action, self.state.state, self._validators, self._byte_vector
        )
        if read > len(self._bytes):
            return None
        self.forget()
        self.made += 1
        if self.module.can_apply(action, self.state.state):
            self._illegal_in_a_row = 0
            return action
        self.illegal += 1
        self._illegal_in_a_row += 1
        if self._illegal_in_a_row < MAX_ILLEGAL_IN_A_ROW:
            return None
        self._illegal_in_a_row = 0
        return self.random_action()

    def random_action(self):
        """A random legal action, for which each byte action counts once."""
        if not self._byte_actions():
            return self.state.actions[self.random_index()]
        action = self.state.random_action(self.byte_rng)
        if action is None:
            raise RuntimeError(
                "from_random found no legal action, and the game is not over:\n"
                + str(self.state)
            )
        return action

    def apply(self, action):
        self.module.apply(action, self.state.state)
        self.resolve_chance()

    def step(self, index: int):
        action = self.pick(index)
        if action is not None:
            self.apply(action)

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
            self.module.apply(self.random_action(), self.state.state)

    def action(self, index: int):
        return self.state.actions[index]

    def describe(self, index: int) -> str:
        """What the seat decides with this index."""
        if self._making is not None:
            return f"byte {len(self._bytes)} is {index}"
        listed = len(self.state.actions)
        if index < listed:
            return str(self.action(index))
        action = self._byte_actions()[index - listed]
        return f"{action} with values made from bytes"

    def print(self):
        self.state.print()

    def pretty_print(self):
        self.state.pretty_print()
