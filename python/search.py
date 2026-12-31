import json
import os
import sys
import tempfile
from dataclasses import asdict
from datetime import datetime

from command_line import load_program_from_args, make_rlc_argparse
from ml.env import exit_on_invalid_env
from ml.ppo.search import (
    cast,
    format_summary,
    learn_flags,
    parse_param,
    run_search,
    summarize,
)
from ml.ppo.train import Config, hide_cuda_for_cpu


def main():
    parser = make_rlc_argparse(
        "search",
        description="Search training hyperparameters for the provided rl file. "
        "Each configuration is trained in its own process and scored by its "
        "evaluations at the end of training.",
    )
    parser.add_argument(
        "--param",
        "-p",
        action="append",
        default=[],
        metavar="NAME=VALUES",
        help="parameter to search, as a list of choices (lr=1e-4,3e-4,1e-3), "
        "a uniform range (random_opponent_ratio=0:0.3), a log-uniform range "
        "(lr=log:1e-4:1e-3) or an integer range (layers=int:2:4). NAME is a "
        "field of ml.ppo.train.Config. Can be repeated.",
    )
    parser.add_argument(
        "--set",
        action="append",
        default=[],
        metavar="NAME=VALUE",
        help="fixed value of a Config field for every run. Can be repeated.",
    )
    parser.add_argument(
        "--trials",
        type=int,
        default=0,
        help="number of random configurations to sample; 0 tries every "
        "combination of choices (required when a range is given)",
    )
    parser.add_argument("--seeds", type=int, default=1, help="runs per configuration")
    parser.add_argument("--seed", type=int, default=0, help="seed of the first run")
    parser.add_argument("--search-seed", type=int, default=0, help="seed for sampling configurations")
    parser.add_argument(
        "--total-steps", type=int, default=1_000_000, help="training steps of every run"
    )
    parser.add_argument("--workers", type=int, default=1, help="runs trained at the same time")
    parser.add_argument("--threads", type=int, default=1, help="torch threads per run")
    parser.add_argument(
        "--metric",
        default="auto",
        help="'lookahead' (win rate against the lookahead player, the default "
        "for games with several players), 'random' (win rate against a random "
        "player, or score for one player games) or any key of metrics.jsonl",
    )
    parser.add_argument(
        "--score-tail",
        type=float,
        default=0.2,
        help="fraction of training at the end whose evaluations are averaged",
    )
    parser.add_argument("--eval-games", type=int, default=200, help="games per evaluation")
    parser.add_argument(
        "--evals-per-run",
        type=int,
        default=20,
        help="evaluations spread over each run, unless eval_interval is searched or set",
    )
    parser.add_argument(
        "--round-robin",
        type=int,
        default=0,
        metavar="GAMES",
        help="also play every final network against every other one for GAMES games",
    )
    parser.add_argument("--device", default="cpu", help="device of every run")
    parser.add_argument(
        "--no-tensorboard",
        action="store_true",
        default=False,
        help="do not start a tensorboard server or write tensorboard logs",
    )
    parser.add_argument(
        "--output-dir",
        default="",
        help="where runs and results.jsonl are written. Runs already in its "
        "results.jsonl are skipped, so a search can be resumed.",
    )
    args = parser.parse_args()
    hide_cuda_for_cpu(args.device)

    space = dict(parse_param(p) for p in args.param)
    fixed = {}
    for item in args.set:
        if "=" not in item:
            parser.error(f"expected NAME=VALUE, got '{item}'")
        name, value = (s.strip() for s in item.split("=", 1))
        fixed[name] = cast(name, value)
    overlap = set(space) & set(fixed)
    if overlap:
        parser.error(f"both searched and set: {', '.join(sorted(overlap))}")

    base = Config(
        total_steps=args.total_steps,
        eval_games=args.eval_games,
        seed=args.seed,
        device=args.device,
        eval_interval=0 if "eval_interval" not in fixed else fixed["eval_interval"],
    )
    for name, value in fixed.items():
        setattr(base, name, value)

    output_dir = args.output_dir or os.path.join(
        tempfile.gettempdir(), "rlc-search", datetime.now().strftime("%Y_%m_%d_%H_%M_%S")
    )
    print(f"writing runs to {output_dir}")
    if not args.no_tensorboard:
        try:
            from tensorboard.program import TensorBoard

            tb = TensorBoard()
            tb.configure(argv=[None, "--logdir", output_dir])
            print(f"tensorboard at {tb.launch()}")
        except ImportError:
            print("tensorboard is not installed, skipping it")

    with load_program_from_args(args, optimize=True) as program:
        exit_on_invalid_env(program, lists_actions=False)
        if program.module_path is None:
            parser.error("the search needs a program loaded from a file")
        results = run_search(
            program,
            space,
            base,
            output_dir,
            trials=args.trials,
            seeds=args.seeds,
            workers=args.workers,
            threads=args.threads,
            metric=args.metric,
            tail=args.score_tail,
            evals_per_run=args.evals_per_run,
            round_robin_games=args.round_robin,
            search_seed=args.search_seed,
            tensorboard=not args.no_tensorboard,
        )

    rows = summarize(results)
    if not rows:
        sys.exit("no run finished")
    with open(os.path.join(output_dir, "summary.json"), "w") as f:
        json.dump(rows, f, indent=2)
    print()
    print(format_summary(rows))
    best = rows[0]
    flags = learn_flags({**fixed, **best["params"]})
    print()
    print(f"best: {best['name']} with score {best['score']:.3f}")
    print("rlc-learn options: " + " ".join(flags))
    if not args.no_tensorboard:
        print(f"to browse the runs later: tensorboard --logdir {output_dir}")


if __name__ == "__main__":
    main()
