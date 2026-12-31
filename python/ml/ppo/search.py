"""
Hyperparameter search for the PPO trainer.

A search space maps `Config` field names to a list of choices or to a range.
Without ranges every combination of choices is tried (grid search); with
ranges, or when a number of trials is requested, configurations are sampled
at random. Every configuration is trained once per seed in its own process
and scored by the mean of its evaluations over the last part of training.
Optionally, the final networks of all runs play a round robin, which does not
reward overfitting to one fixed evaluation opponent.
"""

import itertools
from pathlib import Path
import json
import math
import os
import random
import sys
from concurrent.futures import ProcessPoolExecutor, as_completed
from dataclasses import asdict, dataclass, fields
import multiprocessing

import numpy as np

from .train import Config

# Config fields a search may not change: they are set by the search itself.
RESERVED = {"seed", "log_dir", "output", "load", "resume", "tensorboard", "device"}

# rlc-learn flag for each Config field, used to print the best configuration.
LEARN_FLAGS = {
    "total_steps": "--total-steps",
    "envs": "--envs",
    "steps_per_env": "--steps-per-env",
    "lr": "--lr",
    "gamma": "--gamma",
    "gae_lambda": "--gae-lambda",
    "clip": "--clip-param",
    "epochs": "--epochs",
    "minibatches": "--minibatches",
    "ent_coef": "--entropy-coeff",
    "final_ent_coef": "--final-entropy-coeff",
    "vf_coef": "--vf-coeff",
    "max_grad_norm": "--max-grad-norm",
    "target_kl": "--target-kl",
    "hidden": "--hidden-size",
    "layers": "--layers",
    "action_head": "--action-head",
    "league_ratio": "--league-ratio",
    "league_sampling": "--league-sampling",
    "random_opponent_ratio": "--random-opponent-ratio",
    "lookahead_opponent_ratio": "--lookahead-opponent-ratio",
    "snapshot_interval": "--snapshot-interval",
    "pool_size": "--pool-size",
    "eval_interval": "--eval-interval",
    "eval_games": "--eval-games",
    "eval_temperature": "--eval-temperature",
    "save_interval": "--model-save-frequency",
    "max_episode_length": "--max-episode-length",
}

_TYPES = {f.name: f.type for f in fields(Config)}


def _field_type(name):
    if name not in _TYPES:
        raise ValueError(f"unknown training parameter '{name}', expected one of: "
                         + ", ".join(n for n in _TYPES if n not in RESERVED))
    if name in RESERVED:
        raise ValueError(f"'{name}' is set by the search and cannot be searched")
    t = _TYPES[name]
    return {"int": int, "float": float, "bool": bool, "str": str}.get(t, t) if isinstance(t, str) else t


def cast(name, text):
    """Convert `text` to the type of Config field `name`."""
    t = _field_type(name)
    if t is bool:
        lowered = text.strip().lower()
        if lowered in ("1", "true", "yes", "on"):
            return True
        if lowered in ("0", "false", "no", "off"):
            return False
        raise ValueError(f"'{text}' is not a boolean for '{name}'")
    if t is int:
        return int(float(text))
    return t(text)


@dataclass(frozen=True)
class Range:
    """A continuous or integer interval sampled uniformly, or log-uniformly."""

    low: float
    high: float
    log: bool = False
    integer: bool = False

    def sample(self, rng):
        if self.log:
            value = math.exp(rng.uniform(math.log(self.low), math.log(self.high)))
        else:
            value = rng.uniform(self.low, self.high)
        return int(round(value)) if self.integer else value


def parse_param(spec):
    """Parse `name=a,b,c`, `name=low:high`, `name=log:low:high` or
    `name=int:low:high` into (name, list of choices or Range)."""
    if "=" not in spec:
        raise ValueError(f"expected name=values, got '{spec}'")
    name, values = (s.strip() for s in spec.split("=", 1))
    t = _field_type(name)
    parts = values.split(":")
    if len(parts) > 1:
        kind = parts[0] if len(parts) == 3 else ""
        if kind not in ("", "log", "int") or len(parts) not in (2, 3):
            raise ValueError(f"bad range '{values}' for '{name}'")
        if t not in (int, float):
            raise ValueError(f"'{name}' is not numeric and cannot take a range")
        low, high = float(parts[-2]), float(parts[-1])
        if low > high:
            raise ValueError(f"empty range '{values}' for '{name}'")
        if kind == "log" and low <= 0:
            raise ValueError(f"log range for '{name}' must be positive")
        return name, Range(low, high, log=kind == "log", integer=t is int or kind == "int")
    choices = [cast(name, v) for v in values.split(",") if v.strip()]
    if not choices:
        raise ValueError(f"no values for '{name}'")
    return name, choices


def configurations(space, trials=0, seed=0):
    """List the configurations to try. `space` maps names to choices or
    Ranges. A grid is used when there are no ranges and `trials` is 0;
    otherwise `trials` configurations are sampled."""
    names = list(space)
    has_range = any(isinstance(v, Range) for v in space.values())
    if has_range and trials <= 0:
        raise ValueError("ranges need a number of trials")
    if trials <= 0:
        return [dict(zip(names, combo)) for combo in itertools.product(*space.values())]
    rng = random.Random(seed)
    out = []
    for _ in range(trials):
        out.append({
            n: v.sample(rng) if isinstance(v, Range) else rng.choice(v) for n, v in space.items()
        })
    return out


def trial_name(index, params):
    def fmt(v):
        return f"{v:.3g}" if isinstance(v, float) else str(v)

    text = "_".join(f"{k}={fmt(v)}" for k, v in params.items())
    return f"t{index:03d}" + (f"_{text}" if text else "")


def learn_flags(params):
    """rlc-learn command line options that reproduce `params`."""
    out = []
    for name, value in params.items():
        if name == "anneal_lr":
            if not value:
                out.append("--no-anneal-lr")
        elif name in ("value_norm", "eval_lookahead"):
            if value:
                out.append("--" + name.replace("_", "-"))
        elif name in LEARN_FLAGS:
            if name == "league_ratio" and value > 0:
                out.append("--league-play")
            out += [LEARN_FLAGS[name], f"{value:.4g}" if isinstance(value, float) else str(value)]
    return out


def score_run(rows, key, tail=0.2):
    """Mean of metric `key` over the evaluations in the last `tail` fraction
    of training. Falls back to the last evaluation."""
    evals = [r for r in rows if key in r]
    if not evals:
        return None
    last = rows[-1]["step"]
    window = [r[key] for r in evals if r["step"] >= last * (1 - tail)] or [evals[-1][key]]
    return float(np.mean(window))


def metric_key(metric, num_players):
    if metric == "auto":
        metric = "lookahead" if num_players > 1 else "random"
    if metric == "lookahead":
        if num_players < 2:
            raise ValueError("the lookahead metric needs a game with several players")
        return "eval/vs_lookahead_win_rate"
    if metric == "random":
        return "eval/vs_random_win_rate" if num_players > 1 else "eval/vs_random_learner_score"
    return metric  # any key written to metrics.jsonl


def _run_trial(wrapper, action, cfg_dict, threads):
    """Body of a worker process: train one configuration."""
    import torch

    from rlc import Program

    from .train import Trainer, hide_cuda_for_cpu

    hide_cuda_for_cpu(cfg_dict["device"])
    torch.set_num_threads(threads)
    cfg = Config(**cfg_dict)
    os.makedirs(cfg.log_dir, exist_ok=True)
    # A retried trial must not score a previous attempt's metrics.
    Path(cfg.log_dir, "metrics.jsonl").write_text("")
    with open(os.path.join(cfg.log_dir, "train.log"), "w") as log:
        stdout = sys.stdout
        sys.stdout = log
        try:
            Trainer(Program(wrapper, action=action), cfg).train()
        finally:
            sys.stdout = stdout
    with open(os.path.join(cfg.log_dir, "metrics.jsonl")) as f:
        return [json.loads(line) for line in f]


@dataclass
class Result:
    name: str
    params: dict
    seed: int
    score: float
    steps_per_second: float
    network: str
    round_robin: float = float("nan")


def run_search(program, space, base, output_dir, trials=0, seeds=1, workers=1,
               threads=1, metric="auto", tail=0.2, evals_per_run=20,
               round_robin_games=0, search_seed=0, tensorboard=True, print_fn=print):
    """Train every configuration of `space` on top of the Config `base` and
    return the Results sorted by mean score across seeds. Runs already
    listed in `output_dir/results.jsonl` are not repeated. With
    `tensorboard`, every run writes TensorBoard logs in its own directory and
    its parameters and score go to the HParams tab."""
    from .env import GameEnv, game_identity

    if not getattr(program, "module_path", None):
        raise ValueError("the search needs a program loaded from a file")
    spec = GameEnv(program).spec
    key = metric_key(metric, spec.num_players)
    os.makedirs(output_dir, exist_ok=True)
    results_path = os.path.join(output_dir, "results.jsonl")
    configs = configurations(space, trials, search_seed)
    manifest = Path(output_dir) / "search.json"
    settings = json.dumps({
        "game": game_identity(program), "base": asdict(base), "configs": configs,
        "metric": key, "tail": tail, "evals_per_run": evals_per_run, "threads": threads,
    }, sort_keys=True, indent=2)
    if manifest.exists():
        if manifest.read_text() != settings:
            raise ValueError("search settings or game changed, choose a new output directory")
    elif os.path.exists(results_path):
        raise ValueError("unverified legacy search results, choose a new output directory")
    else:
        manifest.write_text(settings)
    done = {}
    if os.path.exists(results_path):
        with open(results_path) as f:
            for line in f:
                r = Result(**json.loads(line))
                done[(r.name, r.seed)] = r

    jobs = []
    results = []
    for index, params in enumerate(configs):
        name = trial_name(index, params)
        for s in range(seeds):
            seed = base.seed + s
            cached = done.get((name, seed))
            if cached and cached.params == params and os.path.isfile(cached.network):
                results.append(cached)
                continue
            cfg = Config(**{**asdict(base), **params})
            run_dir = os.path.join(output_dir, f"{name}_s{seed}")
            cfg.seed = seed
            cfg.log_dir = run_dir
            cfg.output = os.path.join(run_dir, "network")
            cfg.tensorboard = tensorboard
            cfg.load = cfg.resume = ""
            if "vs_lookahead" in key:
                cfg.eval_lookahead = True
            if cfg.eval_interval <= 0:
                batch = cfg.envs * cfg.steps_per_env
                cfg.eval_interval = max(cfg.total_steps // (batch * evals_per_run), 1)
            jobs.append((name, params, seed, cfg))

    print_fn(f"{len(configs)} configurations x {seeds} seeds, {len(jobs)} runs to do, "
             f"scored by {key}")
    if jobs:
        ctx = multiprocessing.get_context("spawn")
        with ProcessPoolExecutor(max_workers=workers, mp_context=ctx) as pool, \
                open(results_path, "a") as out:
            futures = {
                pool.submit(_run_trial, program.module_path, program.action, asdict(cfg), threads): (name, params, seed, cfg)
                for name, params, seed, cfg in jobs
            }
            for future in as_completed(futures):
                name, params, seed, cfg = futures[future]
                try:
                    rows = future.result()
                except Exception as e:  # keep the other runs going
                    print_fn(f"{name} seed {seed} failed: {e!r}")
                    continue
                sps = [r["train/steps_per_second"] for r in rows if "train/steps_per_second" in r]
                score = score_run(rows, key, tail)
                if score is None:
                    print_fn(f"{name} seed {seed} logged no '{key}'")
                    continue
                result = Result(name, params, seed, score, sps[-1] if sps else 0.0, cfg.output)
                results.append(result)
                out.write(json.dumps(asdict(result)) + "\n")
                out.flush()
                if tensorboard:
                    write_hparams(result, key)
                print_fn(f"{name} seed {seed}: {score:.3f} ({result.steps_per_second:.0f} steps/s)")

    if round_robin_games > 0 and spec.num_players > 1 and len(results) > 1:
        round_robin(program, results, round_robin_games, print_fn, base.max_episode_length)
        if tensorboard:
            for result in results:
                write_hparams(result, key)
    return results


def write_hparams(result, key):
    """Record the parameters and score of a run for TensorBoard's HParams
    tab, in the `hparams` directory next to the run's own logs. The
    directory is rewritten, so a later round robin replaces the entry."""
    import shutil

    try:
        from torch.utils.tensorboard import SummaryWriter
    except ImportError:
        return
    run_dir = os.path.dirname(result.network)
    hparams_dir = os.path.join(run_dir, "hparams")
    shutil.rmtree(hparams_dir, ignore_errors=True)
    params = {
        k: v if isinstance(v, (int, float, str, bool)) else str(v)
        for k, v in result.params.items()
    }
    params["seed"] = result.seed
    params["trial"] = result.name
    metrics = {"search/score": result.score, "search/steps_per_second": result.steps_per_second}
    if not math.isnan(result.round_robin):
        metrics["search/round_robin"] = result.round_robin
    with SummaryWriter(hparams_dir) as writer:
        writer.add_hparams(params, metrics, run_name=".")
        writer.add_text("search/metric", key)


def round_robin(program, results, games, print_fn=print, max_length=0):
    """Play every final network against every other one and store each
    run's mean win rate in `round_robin`."""
    from .agents import ModelAgent
    from .train import Trainer

    with open(os.devnull, "w") as quiet:
        stdout, sys.stdout = sys.stdout, quiet
        try:
            trainers = [
                Trainer(program, Config(envs=1, max_episode_length=max_length, load=r.network, log_dir="", output="",
                                        tensorboard=False, device="cpu", seed=i))
                for i, r in enumerate(results)
            ]
        finally:
            sys.stdout = stdout
    wins = [[] for _ in results]
    for a, b in itertools.combinations(range(len(results)), 2):
        opponent = ModelAgent(trainers[b].net, trainers[b].device, name="opponent")
        rate = trainers[a].evaluate(opponent, games)["win_rate"]
        wins[a].append(rate)
        wins[b].append(1 - rate)
    for r, w in zip(results, wins):
        r.round_robin = float(np.mean(w))
    print_fn(f"round robin of {len(results)} networks, {games} games per pair")


def summarize(results):
    """Group results by configuration: list of dicts sorted by mean score."""
    groups = {}
    for r in results:
        groups.setdefault(r.name, []).append(r)
    rows = []
    for name, rs in groups.items():
        rr = [r.round_robin for r in rs if not math.isnan(r.round_robin)]
        rows.append({
            "name": name,
            "params": rs[0].params,
            "score": float(np.mean([r.score for r in rs])),
            "scores": [r.score for r in sorted(rs, key=lambda r: r.seed)],
            "round_robin": float(np.mean(rr)) if rr else None,
            "steps_per_second": float(np.mean([r.steps_per_second for r in rs])),
        })
    rows.sort(key=lambda r: -r["score"])
    return rows


def format_summary(rows):
    lines = []
    for row in rows:
        rr = f" round_robin={row['round_robin']:.3f}" if row["round_robin"] is not None else ""
        seeds = ",".join(f"{s:.3f}" for s in row["scores"])
        lines.append(f"{row['score']:.3f} [{seeds}]{rr} {row['steps_per_second']:.0f} steps/s  {row['name']}")
    return "\n".join(lines)
