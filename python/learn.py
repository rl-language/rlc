import tempfile
from datetime import datetime
from os import path

from command_line import load_program_from_args, make_rlc_argparse
from ml.env import exit_on_invalid_env
from ml.ppo.train import Config, hide_cuda_for_cpu, train


def main():
    parser = make_rlc_argparse(
        "train", description="Train a network on the provided rl file"
    )
    defaults = Config()
    parser.add_argument(
        "--output",
        "-o",
        type=str,
        nargs="?",
        help="path where to write the trained network",
        default="network",
    )
    parser.add_argument("--load", default="", type=str, help="initialize weights from a checkpoint")
    parser.add_argument("--resume", default="", help="resume a full training checkpoint with matching training settings")
    parser.add_argument(
        "--total-steps",
        default=100_000_000,
        type=int,
        help="decisions taken by the trained network before training stops",
    )
    parser.add_argument("--envs", default=defaults.envs, type=int, help="games played in parallel")
    parser.add_argument(
        "--steps-per-env",
        default=defaults.steps_per_env,
        type=int,
        help="decisions collected from each game between updates",
    )
    parser.add_argument("--lr", default=defaults.lr, type=float)
    parser.add_argument(
        "--no-anneal-lr",
        action="store_true",
        default=False,
        help="keep the learning rate constant instead of decaying it to zero",
    )
    parser.add_argument("--gamma", default=defaults.gamma, type=float)
    parser.add_argument("--gae-lambda", default=defaults.gae_lambda, type=float)
    parser.add_argument("--clip-param", default=defaults.clip, type=float)
    parser.add_argument("--epochs", default=defaults.epochs, type=int)
    parser.add_argument("--minibatches", default=defaults.minibatches, type=int)
    parser.add_argument("--entropy-coeff", default=defaults.ent_coef, type=float)
    parser.add_argument(
        "--final-entropy-coeff",
        default=-1.0,
        type=float,
        help="decay the entropy coefficient linearly to this value over the run. "
        "A negative value keeps --entropy-coeff constant",
    )
    parser.add_argument(
        "--value-norm",
        action="store_true",
        default=False,
        help="train the value head on returns normalized by their running mean "
        "and standard deviation",
    )
    parser.add_argument("--vf-coeff", default=defaults.vf_coef, type=float)
    parser.add_argument("--max-grad-norm", default=defaults.max_grad_norm, type=float)
    parser.add_argument(
        "--target-kl",
        default=defaults.target_kl,
        type=float,
        help="stop the epochs of an update early when the KL exceeds this, 0 disables it",
    )
    parser.add_argument(
        "--hidden-size",
        default=defaults.hidden,
        type=int,
        help="width of the hidden layers. 0 uses the largest of the observation "
        "size, the largest policy table and 256",
    )
    parser.add_argument(
        "--layers", default=defaults.layers, type=int, help="hidden layers per network"
    )
    parser.add_argument(
        "--action-head",
        choices=["group", "shared"],
        default=defaults.action_head,
        help="group: one output head per resumption group. shared: one set of "
        "output slots for all groups, which uses less memory with many actions",
    )
    parser.add_argument(
        "--league-play",
        default=False,
        action="store_true",
        help="play part of the games against frozen earlier networks",
    )
    parser.add_argument(
        "--league-ratio",
        default=0.5,
        type=float,
        help="fraction of games played against earlier networks with --league-play",
    )
    parser.add_argument(
        "--random-opponent-ratio",
        default=Config().random_opponent_ratio,
        type=float,
        help="fraction of games where every other seat plays uniformly at random",
    )
    parser.add_argument(
        "--lookahead-opponent-ratio",
        default=Config().lookahead_opponent_ratio,
        type=float,
        help="fraction of games against a player that takes immediate wins and "
        "blocks immediate losses. It copies the game for every candidate move",
    )
    parser.add_argument(
        "--league-sampling",
        choices=["pfsp", "uniform"],
        default=Config().league_sampling,
        help="pfsp: pick earlier networks the learner loses to more often. "
        "uniform: pick them uniformly",
    )
    parser.add_argument("--snapshot-interval", default=defaults.snapshot_interval, type=int)
    parser.add_argument("--pool-size", default=defaults.pool_size, type=int)
    parser.add_argument(
        "--eval-interval",
        default=defaults.eval_interval,
        type=int,
        help="updates between evaluations, 0 disables them",
    )
    parser.add_argument("--eval-games", default=defaults.eval_games, type=int)
    parser.add_argument(
        "--eval-lookahead",
        action="store_true",
        default=False,
        help="also evaluate against a player that takes immediate wins and blocks "
        "immediate losses. It copies the game for every candidate move",
    )
    parser.add_argument(
        "--eval-temperature",
        default=Config().eval_temperature,
        type=float,
        help="sampling temperature of the network during evaluation, 0 is greedy",
    )
    parser.add_argument(
        "--model-save-frequency",
        default=defaults.save_interval,
        type=int,
        help="updates between checkpoints",
    )
    parser.add_argument(
        "--max-episode-length",
        default=0,
        type=int,
        help="cut games longer than this many decisions, 0 disables it",
    )
    parser.add_argument("--seed", default=0, type=int)
    parser.add_argument(
        "--device",
        default="auto",
        type=str,
        help="torch device used for training. auto picks cuda when it is available",
    )
    parser.add_argument(
        "--log-dir",
        default="",
        type=str,
        help="where metrics are written, a fresh temporary directory by default",
    )
    parser.add_argument(
        "--no-tensorboard",
        action="store_true",
        default=False,
        help="do not start a tensorboard server or write tensorboard logs",
    )
    args = parser.parse_args()
    hide_cuda_for_cpu(args.device)

    log_dir = args.log_dir or path.join(
        tempfile.gettempdir(), "rlc-learn", datetime.now().strftime("%Y_%m_%d_%H_%M_%S")
    )
    print(f"logging to {log_dir}")

    if not args.no_tensorboard:
        try:
            from tensorboard.program import TensorBoard

            tb = TensorBoard()
            tb.configure(argv=[None, "--logdir", log_dir])
            print(f"tensorboard at {tb.launch()}")
        except ImportError:
            print("tensorboard is not installed, skipping it")

    config = Config(
        total_steps=args.total_steps,
        envs=args.envs,
        steps_per_env=args.steps_per_env,
        lr=args.lr,
        anneal_lr=not args.no_anneal_lr,
        gamma=args.gamma,
        gae_lambda=args.gae_lambda,
        clip=args.clip_param,
        epochs=args.epochs,
        minibatches=args.minibatches,
        ent_coef=args.entropy_coeff,
        final_ent_coef=args.final_entropy_coeff,
        value_norm=args.value_norm,
        vf_coef=args.vf_coeff,
        max_grad_norm=args.max_grad_norm,
        target_kl=args.target_kl,
        hidden=args.hidden_size,
        layers=args.layers,
        action_head=args.action_head,
        league_ratio=args.league_ratio if args.league_play else 0.0,
        random_opponent_ratio=args.random_opponent_ratio,
        lookahead_opponent_ratio=args.lookahead_opponent_ratio,
        league_sampling=args.league_sampling,
        snapshot_interval=args.snapshot_interval,
        pool_size=args.pool_size,
        eval_interval=args.eval_interval,
        eval_games=args.eval_games,
        eval_lookahead=args.eval_lookahead,
        eval_temperature=args.eval_temperature,
        save_interval=args.model_save_frequency,
        max_episode_length=args.max_episode_length,
        seed=args.seed,
        device=args.device,
        log_dir=log_dir,
        output=args.output,
        load=args.load,
        resume=args.resume,
        tensorboard=not args.no_tensorboard,
    )

    with load_program_from_args(args, optimize=True) as program:
        exit_on_invalid_env(program, lists_actions=False)
        train(program, config)


if __name__ == "__main__":
    main()
