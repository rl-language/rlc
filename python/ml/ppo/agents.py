"""
Agents that choose moves for a batch of games, and a driver that advances
several games at once while different agents control different seats.
"""

from collections import defaultdict

import numpy as np
import torch as th


class RandomAgent:
    name = "random"

    def __init__(self, seed=None):
        self.rng = np.random.default_rng(seed)

    def act(self, obs, groups, masks):
        actions = np.empty(len(masks), dtype=np.int64)
        for i, mask in enumerate(masks):
            legal = np.flatnonzero(mask)
            actions[i] = legal[self.rng.integers(len(legal))]
        return actions, None, None


class LookaheadAgent:
    """
    A tactical baseline that works for any game with a score function. It
    plays a move that wins on the spot when one exists, avoids moves after
    which an opponent can win with a single reply, and otherwise plays at
    random. A win means the game is over and the player has the strictly
    highest score. It copies the game state for every candidate move, so it
    is meant for evaluation, not for games with very many actions.
    """

    name = "lookahead"
    needs_envs = True

    def __init__(self, seed=None):
        self.rng = np.random.default_rng(seed)

    @staticmethod
    def _wins(env, state, player):
        if state.resume_index != -1:
            return False
        scores = [env.score_of(state, p) for p in range(env.spec.num_players)]
        others = [s for p, s in enumerate(scores) if p != player]
        return not others or scores[player] > max(others)

    def _choose(self, env, player):
        root = env.state.state
        legal = [int(i) for i in env.legal_indices()]
        listed = 0 if env.is_making() else len(env.state.actions)
        # what a byte leads to is not known, and neither is what is made of them
        safe = [index for index in legal if index >= listed]
        for index in legal[: len(legal) - len(safe)]:
            child = env.child(root, env.action(index))
            if self._wins(env, child, player):
                return index
            if child.resume_index == -1:
                safe.append(index)
                continue
            replier = env.player_of(child)
            if replier < 0 or replier == player:
                safe.append(index)
                continue
            table = env.table_of(child)
            if not any(
                env.module.can_apply(reply, child)
                and self._wins(env, env.child(child, reply), replier)
                for reply in table
            ):
                safe.append(index)
        choices = safe or legal
        return choices[self.rng.integers(len(choices))]

    def act_envs(self, envs, players):
        actions = np.array(
            [self._choose(env, p) for env, p in zip(envs, players)], dtype=np.int64
        )
        return actions, None, None


class ModelAgent:
    def __init__(self, net, device="cpu", greedy=False, name="model", temperature=1.0):
        self.net = net
        self.device = device
        self.greedy = greedy
        self.temperature = temperature
        self.name = name

    def act(self, obs, groups, masks):
        action, logp, value = self.net.act(
            th.as_tensor(obs, device=self.device),
            th.as_tensor(groups, device=self.device),
            th.as_tensor(masks, device=self.device),
            greedy=self.greedy,
            temperature=self.temperature,
        )
        return action.cpu().numpy(), logp.cpu().numpy(), value.cpu().numpy()


def observe_batch(envs, indices, players):
    obs = np.stack([envs[e].observe(p) for e, p in zip(indices, players)])
    groups = np.array([envs[e].group() for e in indices], dtype=np.int64)
    masks = np.stack([envs[e].mask() for e in indices])
    return obs, groups, masks


def advance(envs, active, agent_for, on_done, stop_agent=None, max_length=0):
    """
    Play moves in the games listed in `active` until every one of them is
    waiting on a seat controlled by `stop_agent`. Moves of other agents are
    batched per agent. `agent_for(e, p)` names the agent of seat p in game e.
    When a game ends, `on_done(e)` decides whether it continues (it should
    then have reset the game) or leaves `active`.
    """
    while True:
        waiting = defaultdict(list)
        for e in list(active):
            env = envs[e]
            while env.is_done() or (max_length and env.length >= max_length):
                if not on_done(e, truncated=not env.is_done()):
                    active.discard(e)
                    break
            if e not in active:
                continue
            p = env.current_player()
            agent = agent_for(e, p)
            if agent is not stop_agent:
                waiting[id(agent)].append((agent, e, p))
        if not waiting:
            return
        for items in waiting.values():
            agent = items[0][0]
            indices = [e for _, e, _ in items]
            players = [p for _, _, p in items]
            if getattr(agent, "needs_envs", False):
                actions, _, _ = agent.act_envs([envs[e] for e in indices], players)
            else:
                obs, groups, masks = observe_batch(envs, indices, players)
                actions, _, _ = agent.act(obs, groups, masks)
            for e, a in zip(indices, actions):
                envs[e].step(int(a))
