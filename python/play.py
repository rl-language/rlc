import sys

from command_line import load_program_from_args, make_rlc_argparse
from ml.ppo.agents import ModelAgent, observe_batch
from ml.ppo.env import GameEnv
from ml.ppo.model import PolicyValueNet


def play_game(env, agent, out):
    env.reset()
    while not env.is_done():
        if env.is_chance():
            action = env.random_action()
        else:
            player = env.current_player()
            obs, groups, masks = observe_batch([env], [0], [player])
            action = env.pick(int(agent.act(obs, groups, masks)[0][0]))
        # the network has to pick the bytes of some actions
        if action is None:
            continue
        out.write(str(action) + "\n")
        env.apply(action)


def main():
    parser = make_rlc_argparse("play", description="runs a action of the simulation")
    parser.add_argument(
        "--output",
        "-o",
        type=str,
        nargs="?",
        help="path where to write the output",
        default="-",
    )
    parser.add_argument("checkpoint", type=str)
    parser.add_argument("--print-scores", action="store_true", default=False)
    parser.add_argument("--iterations", default=1, type=int)
    parser.add_argument("--progress", action="store_true", default=False)
    parser.add_argument(
        "--greedy",
        action="store_true",
        default=False,
        help="always pick the most likely action instead of sampling",
    )
    parser.add_argument(
        "--temperature",
        default=1.0,
        type=float,
        help="sampling temperature, below 1 plays the likely moves more often",
    )
    parser.add_argument("--seed", default=None, type=int)

    args = parser.parse_args()
    with load_program_from_args(args, optimize=True) as program:
        env = GameEnv(program, seed=args.seed, auto_chance=False)
        net = PolicyValueNet.load(args.checkpoint, env.spec).eval()
        agent = ModelAgent(net, greedy=args.greedy, temperature=args.temperature)
        out = open(args.output, "w+") if args.output != "-" else sys.stdout
        for i in range(args.iterations):
            if args.progress:
                print(f"iteration {i}/{args.iterations}")
            out.write(f"# game: {i}\n")
            play_game(env, agent, out)
            if args.print_scores:
                out.write(f"# score: {[float(x) for x in env.scores()]}\n")


if __name__ == "__main__":
    main()
