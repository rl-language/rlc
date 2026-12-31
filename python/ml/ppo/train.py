"""
PPO with self-play for Rulebook games.

Every seat of a game is treated as its own trajectory. A transition starts at
a decision of seat p and ends at the next decision of the same seat, or at the
end of the game. Its reward is the change of p's score in between, so moves
of opponents and chance are part of the environment from p's point of view.
Values are always predicted from the point of view of the seat that acts.

Part of the games can be played against a random player, against a player
that looks one move ahead, or against frozen copies of earlier networks
(league play). League opponents are chosen by prioritized fictitious
self-play: networks the learner loses to are picked more often. The network
is periodically evaluated against a random player, the oldest kept snapshot
and optionally the lookahead player.
"""

import copy
import json
import math
import os
import time
from collections import defaultdict, deque
from dataclasses import dataclass, field, asdict

import numpy as np
import torch as th
from torch import nn
from torch.distributions import Categorical

from .agents import LookaheadAgent, ModelAgent, RandomAgent, advance, observe_batch
from .env import GameEnv, GameSpec, game_identity
from .model import PolicyValueNet


@dataclass
class Config:
    total_steps: int = 1_000_000
    envs: int = 32
    steps_per_env: int = 128
    lr: float = 2.5e-4
    anneal_lr: bool = True
    gamma: float = 0.99
    gae_lambda: float = 0.95
    clip: float = 0.2
    epochs: int = 10
    minibatches: int = 8
    ent_coef: float = 0.02
    final_ent_coef: float = -1.0  # below 0: keep ent_coef for the whole run
    vf_coef: float = 0.5
    max_grad_norm: float = 0.5
    target_kl: float = 0.0
    hidden: int = 0  # 0: GameSpec.default_hidden
    layers: int = 3
    action_head: str = "group"
    value_norm: bool = False
    league_ratio: float = 0.0
    league_sampling: str = "pfsp"
    random_opponent_ratio: float = 0.1
    lookahead_opponent_ratio: float = 0.0
    snapshot_interval: int = 10
    pool_size: int = 10
    eval_interval: int = 10
    eval_games: int = 64
    eval_lookahead: bool = False
    eval_temperature: float = 1.0
    save_interval: int = 20
    max_episode_length: int = 0
    seed: int = 0
    device: str = "auto"
    log_dir: str = ""
    output: str = "network"
    load: str = ""
    resume: str = ""
    tensorboard: bool = True


@dataclass
class Pending:
    """A decision whose outcome is not known yet."""

    obs: np.ndarray
    group: int
    mask: np.ndarray
    action: int
    logp: float
    value: float
    score: float


@dataclass(eq=False)
class Snapshot:
    """A frozen earlier network and how the learner fares against it."""

    updates: int
    agent: ModelAgent
    games: int = 0
    learner_points: float = 0.0  # 1 per learner win, 0.5 per draw

    def learner_win_rate(self) -> float:
        # One win and one loss as a prior, so new snapshots start at 0.5.
        return (self.learner_points + 1.0) / (self.games + 2.0)


def pfsp_weights(win_rates, power=2.0):
    """
    Prioritized fictitious self-play weights from AlphaStar: an opponent the
    learner beats with probability x is picked with weight (1 - x)^power.
    """
    weights = np.power(1.0 - np.asarray(win_rates, dtype=np.float64), power)
    if weights.sum() <= 0:
        return np.full(len(weights), 1.0 / len(weights))
    return weights / weights.sum()


@dataclass
class Assignment:
    """Who controls each seat of one game."""

    learner_seat: int = -1  # -1: the learner controls every seat
    opponent: object = None  # "random", "lookahead" or a Snapshot

    @property
    def kind(self) -> str:
        if self.opponent is None:
            return "self_play"
        if isinstance(self.opponent, Snapshot):
            return "league"
        return self.opponent


class Logger:
    def __init__(self, log_dir, tensorboard):
        self.log_dir = log_dir
        self.file = None
        self.writer = None
        if log_dir:
            os.makedirs(log_dir, exist_ok=True)
            self.file = open(os.path.join(log_dir, "metrics.jsonl"), "a")
            if tensorboard:
                try:
                    from torch.utils.tensorboard import SummaryWriter

                    self.writer = SummaryWriter(log_dir)
                except ImportError:
                    print("tensorboard is not installed, logging to metrics.jsonl only")

    def log(self, step, metrics):
        if self.file:
            self.file.write(json.dumps({"step": step, **metrics}) + "\n")
            self.file.flush()
        if self.writer:
            for key, value in metrics.items():
                self.writer.add_scalar(key, value, step)
        shown = " ".join(
            f"{k.split('/')[-1] if k.startswith('train') else k}={v:.4g}"
            for k, v in metrics.items()
            if k.startswith(("train/", "eval/", "episode/", "league/"))
        )
        print(f"[{step}] {shown}", flush=True)

    def close(self):
        if self.file:
            self.file.close()
        if self.writer:
            self.writer.close()


def compute_gae(stream, gamma, lam):
    """Fill advantage and return for one seat's finished transitions."""
    next_adv = 0.0
    for t in reversed(stream):
        delta = t["reward"] + gamma * (1.0 - t["done"]) * t["next_value"] - t["value"]
        next_adv = delta + gamma * lam * (1.0 - t["end"]) * next_adv
        t["adv"] = next_adv
        t["ret"] = next_adv + t["value"]


def outcome(scores, seat):
    """1 for a win, 0.5 for a shared best score, 0 otherwise."""
    others = np.delete(scores, seat)
    if len(others) == 0:
        return float("nan")
    best = others.max()
    if scores[seat] > best:
        return 1.0
    return 0.5 if scores[seat] == best else 0.0


def resolve_device(name: str) -> th.device:
    """'auto' picks CUDA when torch can use it and the CPU otherwise."""
    if name == "auto":
        return th.device("cuda" if th.cuda.is_available() else "cpu")
    return th.device(name)


def hide_cuda_for_cpu(device: str):
    """Keep a process that trains on the CPU from creating a CUDA context.

    Adam.step checks for CUDA graph capture: when torch sees an available
    accelerator it queries the current CUDA stream, which creates a context
    of a few hundred megabytes on the GPU even if every tensor is on the CPU.
    Hiding the GPUs before CUDA is first used prevents it. Child processes
    inherit the setting."""
    if device == "cpu" and not th.cuda.is_initialized():
        os.environ["CUDA_VISIBLE_DEVICES"] = ""


class Trainer:
    def __init__(self, program, config: Config):
        if config.load and config.resume:
            raise ValueError("choose either --load or --resume")
        if config.max_episode_length < 0:
            raise ValueError("max_episode_length must be nonnegative")
        self.program = program
        self.cfg = config
        self.device = resolve_device(config.device)
        print(f"training on {self.device}")
        self.rng = np.random.default_rng(config.seed)
        th.manual_seed(config.seed)

        self.spec = GameSpec.from_program(program)
        if config.resume:
            data = th.load(config.resume, map_location="cpu", weights_only=False)
            self.net = PolicyValueNet.from_checkpoint(data, config.resume, self.spec, self.device)
        elif config.load:
            self.net = PolicyValueNet.load(config.load, self.spec, self.device)
        else:
            self.net = PolicyValueNet(
                self.spec, config.hidden, config.layers, config.action_head
            ).to(self.device)
        self.opt = th.optim.Adam(self.net.parameters(), lr=config.lr, eps=1e-5)
        self.learner = ModelAgent(self.net, self.device, name="learner")
        self.random_agent = RandomAgent(config.seed + 1)
        self.lookahead_agent = LookaheadAgent(config.seed + 5)

        self.envs = [GameEnv(program, seed=config.seed + 100 + i) for i in range(config.envs)]
        num_players = self.spec.num_players
        self.pending = [[None] * num_players for _ in self.envs]
        self.streams = defaultdict(list)
        self.pool = deque(maxlen=max(config.pool_size, 1))
        self.assignments = [self._new_assignment() for _ in self.envs]
        self.episodes = []
        self.steps = 0
        self.updates = 0
        if config.resume:
            self._restore(data.get("training"))
        self.logger = Logger(config.log_dir, config.tensorboard)

    # ---- seats ---------------------------------------------------------------

    def _new_assignment(self) -> Assignment:
        cfg = self.cfg
        if self.spec.num_players < 2:
            return Assignment()
        seat = int(self.rng.integers(self.spec.num_players))
        roll = self.rng.random()
        for ratio, opponent in (
            (cfg.random_opponent_ratio, "random"),
            (cfg.lookahead_opponent_ratio, "lookahead"),
        ):
            if roll < ratio:
                return Assignment(learner_seat=seat, opponent=opponent)
            roll -= ratio
        if self.pool and roll < cfg.league_ratio:
            return Assignment(learner_seat=seat, opponent=self._pick_snapshot())
        return Assignment()

    def _pick_snapshot(self) -> Snapshot:
        if self.cfg.league_sampling == "uniform":
            return self.pool[int(self.rng.integers(len(self.pool)))]
        weights = pfsp_weights([s.learner_win_rate() for s in self.pool])
        return self.pool[int(self.rng.choice(len(self.pool), p=weights))]

    def _agent_for(self, e, p):
        a = self.assignments[e]
        if a.learner_seat == -1 or a.learner_seat == p:
            return self.learner
        if a.opponent == "random":
            return self.random_agent
        if a.opponent == "lookahead":
            return self.lookahead_agent
        return a.opponent.agent

    def _snapshot(self):
        net = copy.deepcopy(self.net).eval()
        for param in net.parameters():
            param.requires_grad_(False)
        self.pool.append(Snapshot(self.updates, ModelAgent(net, self.device, name="snapshot")))

    # ---- experience ----------------------------------------------------------

    def _finish(self, e, p, reward, done, end, next_value):
        t = self.pending[e][p]
        self.pending[e][p] = None
        self.streams[(e, p)].append(
            {
                "obs": t.obs,
                "group": t.group,
                "mask": t.mask,
                "action": t.action,
                "logp": t.logp,
                "value": t.value,
                "reward": reward,
                "done": float(done),
                "end": float(end),
                "next_value": next_value,
            }
        )

    def _on_done(self, e, truncated=False):
        env = self.envs[e]
        scores = env.scores()
        for p, t in enumerate(self.pending[e]):
            if t is None:
                continue
            next_value = 0.0
            if truncated:
                with th.no_grad():
                    obs = th.as_tensor(env.observe(p)[None], device=self.device)
                    group = th.tensor([env.group()], device=self.device)
                    next_value = self.net.value(obs, group).item()
            self._finish(e, p, scores[p] - t.score, not truncated, True, next_value)
        a = self.assignments[e]
        if isinstance(a.opponent, Snapshot):
            a.opponent.games += 1
            a.opponent.learner_points += outcome(scores, a.learner_seat)
        self.episodes.append(
            {
                "length": env.length,
                "scores": scores,
                "learner_seat": a.learner_seat,
                "kind": a.kind,
                "truncated": truncated,
            }
        )
        self.assignments[e] = self._new_assignment()
        env.reset()
        return True

    def collect(self):
        cfg = self.cfg
        active = set(range(len(self.envs)))
        for _ in range(cfg.steps_per_env):
            advance(self.envs, active, self._agent_for, self._on_done, self.learner,
                    cfg.max_episode_length)
            indices = sorted(active)
            players = [self.envs[e].current_player() for e in indices]
            obs, groups, masks = observe_batch(self.envs, indices, players)
            actions, logps, values = self.learner.act(obs, groups, masks)
            for i, (e, p) in enumerate(zip(indices, players)):
                env = self.envs[e]
                score = env.score(p)
                previous = self.pending[e][p]
                if previous is not None:
                    self._finish(e, p, score - previous.score, False, False, values[i])
                self.pending[e][p] = Pending(
                    obs[i], groups[i], masks[i], int(actions[i]), logps[i], values[i], score
                )
                env.step(int(actions[i]))
                if cfg.max_episode_length and env.length >= cfg.max_episode_length:
                    if not env.is_done():
                        self._on_done(e, truncated=True)
            self.steps += len(indices)

    def _batch(self):
        transitions = []
        for stream in self.streams.values():
            compute_gae(stream, self.cfg.gamma, self.cfg.gae_lambda)
            transitions.extend(stream)
        self.streams.clear()
        if not transitions:
            return None

        def stack(key, dtype):
            return th.as_tensor(
                np.array([t[key] for t in transitions], dtype=dtype), device=self.device
            )

        return {
            "obs": stack("obs", np.float32),
            "group": stack("group", np.int64),
            "mask": stack("mask", bool),
            "action": stack("action", np.int64),
            "logp": stack("logp", np.float32),
            "value": stack("value", np.float32),
            "adv": stack("adv", np.float32),
            "ret": stack("ret", np.float32),
        }

    # ---- optimization --------------------------------------------------------

    def entropy_coef(self) -> float:
        cfg = self.cfg
        if cfg.final_ent_coef < 0:
            return cfg.ent_coef
        frac = min(self.steps / cfg.total_steps, 1.0)
        return cfg.ent_coef + (cfg.final_ent_coef - cfg.ent_coef) * frac

    def update(self, batch):
        cfg = self.cfg
        if cfg.anneal_lr:
            frac = max(1.0 - self.steps / cfg.total_steps, 0.0)
            self.opt.param_groups[0]["lr"] = cfg.lr * frac
        ent_coef = self.entropy_coef()
        if cfg.value_norm:
            self.net.update_value_stats(batch["ret"])
        targets = self.net.normalize(batch["ret"])

        n = len(batch["action"])
        mb_size = max(n // cfg.minibatches, 1)
        stats = defaultdict(list)
        for _ in range(cfg.epochs):
            perm = th.randperm(n, device=self.device)
            stop = False
            for start in range(0, n, mb_size):
                idx = perm[start : start + mb_size]
                obs, group = batch["obs"][idx], batch["group"][idx]
                dist = Categorical(logits=self.net.logits(obs, group, batch["mask"][idx]))
                value = self.net.normalized_value(obs, group)
                logp = dist.log_prob(batch["action"][idx])
                logratio = logp - batch["logp"][idx]
                ratio = logratio.exp()

                adv = batch["adv"][idx]
                if len(idx) > 1:
                    adv = (adv - adv.mean()) / (adv.std() + 1e-8)
                pg_loss = th.max(
                    -adv * ratio, -adv * ratio.clamp(1 - cfg.clip, 1 + cfg.clip)
                ).mean()
                v_loss = 0.5 * ((value - targets[idx]) ** 2).mean()
                entropy = dist.entropy().mean()
                loss = pg_loss - ent_coef * entropy + cfg.vf_coef * v_loss

                self.opt.zero_grad()
                loss.backward()
                nn.utils.clip_grad_norm_(self.net.parameters(), cfg.max_grad_norm)
                self.opt.step()

                with th.no_grad():
                    approx_kl = ((ratio - 1) - logratio).mean().item()
                stats["policy_loss"].append(pg_loss.item())
                stats["value_loss"].append(v_loss.item())
                stats["entropy"].append(entropy.item())
                stats["approx_kl"].append(approx_kl)
                stats["clipfrac"].append(((ratio - 1).abs() > cfg.clip).float().mean().item())
                if cfg.target_kl and approx_kl > 1.5 * cfg.target_kl:
                    stop = True
                    break
            if stop:
                break

        ret, val = batch["ret"], batch["value"]
        var = ret.var().item() if n > 1 else 0.0
        explained = float("nan") if var == 0 else 1 - (ret - val).var().item() / var
        out = {f"train/{k}": float(np.mean(v)) for k, v in stats.items()}
        out["train/explained_variance"] = explained
        out["train/lr"] = self.opt.param_groups[0]["lr"]
        out["train/entropy_coef"] = ent_coef
        out["train/value_mean"] = float(self.net.value_mean)
        out["train/value_std"] = float(self.net.value_std())
        out["train/batch_size"] = n
        out["train/adv_mean"] = batch["adv"].mean().item()
        return out

    # ---- reporting -----------------------------------------------------------

    def episode_metrics(self):
        if not self.episodes:
            return {}
        eps, self.episodes = self.episodes, []
        out = {
            "episode/count": len(eps),
            "episode/length": float(np.mean([e["length"] for e in eps])),
            "episode/truncated": float(np.mean([e["truncated"] for e in eps])),
        }
        made = sum(env.made for env in self.envs)
        if made:
            # of the actions made from bytes, by any player
            out["episode/illegal_actions"] = sum(env.illegal for env in self.envs) / made
            for env in self.envs:
                env.made = env.illegal = 0
        for p in range(self.spec.num_players):
            out[f"episode/score_p{p}"] = float(np.mean([e["scores"][p] for e in eps]))
        for kind, name in (
            ("league", "league"),
            ("random", "vs_random"),
            ("lookahead", "vs_lookahead"),
        ):
            games = [e for e in eps if e["kind"] == kind]
            if games:
                out[f"episode/{name}_games"] = len(games)
                out[f"episode/{name}_learner_score"] = float(
                    np.mean([e["scores"][e["learner_seat"]] for e in games])
                )
        if self.pool:
            rates = [s.learner_win_rate() for s in self.pool]
            out["league/mean_learner_win_rate"] = float(np.mean(rates))
            out["league/min_learner_win_rate"] = float(np.min(rates))
        return out

    def evaluate(self, opponent, games):
        # Evaluation must leave training's sampler and opponents untouched.
        devices = [self.device] if self.device.type == "cuda" else []
        with th.random.fork_rng(devices=devices):
            th.random.default_generator.manual_seed(self.cfg.seed + 6)
            if devices:
                with th.cuda.device(self.device):
                    th.cuda.manual_seed(self.cfg.seed + 6)
            was_training = self.net.training
            try:
                self.net.eval()
                if hasattr(opponent, "rng"):
                    opponent = copy.deepcopy(opponent)
                return self._evaluate(opponent, games)
            finally:
                self.net.train(was_training)

    def _evaluate(self, opponent, games):
        """Play `games` games with the learner in one seat and `opponent` in
        the others. The learner seat rotates. Returns mean scores and the
        learner's win rate."""
        num_players = self.spec.num_players
        learner = ModelAgent(
            self.net, self.device, name="eval", temperature=self.cfg.eval_temperature
        )
        envs = [
            GameEnv(self.program, seed=self.cfg.seed + 10000 + i)
            for i in range(min(games, 16))
        ]
        seats = {e: e % num_players for e in range(len(envs))}
        started = len(envs)
        results = []

        def agent_for(e, p):
            return learner if p == seats[e] else opponent

        def on_done(e, truncated=False):
            nonlocal started
            env = envs[e]
            results.append((env.scores(), seats[e]))
            if started >= games:
                return False
            seats[e] = started % num_players
            started += 1
            env.reset()
            return True

        advance(envs, set(range(len(envs))), agent_for, on_done,
                max_length=self.cfg.max_episode_length)

        learner_scores = [s[seat] for s, seat in results]
        out = {"learner_score": float(np.mean(learner_scores))}
        if num_players > 1:
            out["opponent_score"] = float(
                np.mean([np.delete(s, seat).mean() for s, seat in results])
            )
            out["win_rate"] = float(np.mean([outcome(s, seat) for s, seat in results]))
        return out

    def run_evaluation(self):
        cfg = self.cfg
        metrics = {}
        if cfg.eval_games <= 0:
            return metrics
        for k, v in self.evaluate(RandomAgent(cfg.seed + 7), cfg.eval_games).items():
            metrics[f"eval/vs_random_{k}"] = v
        if cfg.eval_lookahead and self.spec.num_players > 1:
            evaluator = LookaheadAgent(cfg.seed + 4)
            for k, v in self.evaluate(evaluator, cfg.eval_games).items():
                metrics[f"eval/vs_lookahead_{k}"] = v
        if self.spec.num_players == 1:
            baseline = self._random_baseline(cfg.eval_games)
            metrics["eval/random_policy_score"] = baseline
        elif self.pool:
            oldest = self.pool[0]
            for k, v in self.evaluate(oldest.agent, cfg.eval_games).items():
                metrics[f"eval/vs_oldest_snapshot_{k}"] = v
            metrics["eval/oldest_snapshot_update"] = oldest.updates
        return metrics

    def _random_baseline(self, games):
        if not hasattr(self, "_baseline"):
            agent = RandomAgent(self.cfg.seed + 2)
            envs = [GameEnv(self.program, seed=self.cfg.seed + 3)]
            scores = []

            def on_done(e, truncated=False):
                scores.append(envs[e].score(0))
                if len(scores) >= games:
                    return False
                envs[e].reset()
                return True

            advance(envs, {0}, lambda e, p: agent, on_done,
                    max_length=self.cfg.max_episode_length)
            self._baseline = float(np.mean(scores))
        return self._baseline

    # ---- main loop -----------------------------------------------------------

    def save(self):
        if self.cfg.output:
            data = self.net.checkpoint()
            # Save the pool and assignments together to preserve shared
            # snapshots, including opponents already evicted from the pool.
            data["training"] = {
                "game": game_identity(self.program),
                "settings": self._settings(),
                "optimizer": self.opt.state_dict(),
                "steps": self.steps, "updates": self.updates,
                "pool": self.pool, "assignments": self.assignments,
                "pending": self.pending, "streams": self.streams,
                "episodes": self.episodes,
                "games": [(env.initial_rng, env.moves) for env in self.envs],
                "rng": self.rng, "random": self.random_agent.rng,
                "lookahead": self.lookahead_agent.rng,
                "torch": th.get_rng_state(),
                "cuda": th.cuda.get_rng_state(self.device) if self.device.type == "cuda" else None,
            }
            path = os.fspath(self.cfg.output)
            th.save(data, path + ".tmp")
            os.replace(path + ".tmp", path)

    def _settings(self):
        ignored = {"resume", "load", "output", "tensorboard", "log_dir", "device",
                   "save_interval", "total_steps", "eval_interval", "eval_games",
                   "eval_lookahead", "eval_temperature", "hidden", "layers", "action_head"}
        return {k: v for k, v in asdict(self.cfg).items() if k not in ignored}

    def _restore(self, state):
        if state is None:
            raise ValueError("weights-only checkpoint, use --load instead")
        if state["game"] != game_identity(self.program) or state["settings"] != self._settings():
            raise ValueError("resume requires the same game and training settings")
        self.opt.load_state_dict(state["optimizer"])
        self.steps, self.updates = state["steps"], state["updates"]
        self.pool, self.assignments = state["pool"], state["assignments"]
        for snapshot in [*self.pool, *(a.opponent for a in self.assignments)]:
            if isinstance(snapshot, Snapshot):
                snapshot.agent.device = self.device
                snapshot.agent.net.to(self.device)
        self.pending, self.streams = state["pending"], state["streams"]
        self.episodes = state["episodes"]
        for env, (rng, moves) in zip(self.envs, state["games"]):
            env.restore(rng, moves)
        self.rng = state["rng"]
        self.random_agent.rng = state["random"]
        self.lookahead_agent.rng = state["lookahead"]
        th.set_rng_state(state["torch"])
        if self.device.type == "cuda" and state["cuda"] is not None:
            th.cuda.set_rng_state(state["cuda"], self.device)

    def train(self):
        cfg = self.cfg
        start = time.time()
        start_steps = self.steps
        if cfg.league_ratio > 0 and not self.pool:
            self._snapshot()
        while self.steps < cfg.total_steps:
            self.collect()
            batch = self._batch()
            if batch is None:
                continue
            metrics = self.update(batch)
            self.updates += 1
            metrics.update(self.episode_metrics())
            metrics["train/steps_per_second"] = (self.steps - start_steps) / (time.time() - start)
            if cfg.league_ratio > 0 and self.updates % cfg.snapshot_interval == 0:
                self._snapshot()
            if cfg.eval_interval and self.updates % cfg.eval_interval == 0:
                metrics.update(self.run_evaluation())
            self.logger.log(self.steps, metrics)
            if cfg.save_interval and self.updates % cfg.save_interval == 0:
                self.save()
        self.save()
        self.logger.close()
        return self.net


def train(program, config: Config):
    return Trainer(program, config).train()
