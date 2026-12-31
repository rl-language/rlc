import os

import torch

from command_line import load_program_from_args, make_rlc_argparse
from ml.env import exit_on_invalid_env
from ml.ppo.agents import observe_batch
from ml.ppo.env import GameEnv
from ml.ppo.model import PolicyValueNet


def distribution(net, env):
    player = env.current_player()
    obs, groups, masks = observe_batch([env], [0], [player])
    with torch.no_grad():
        dist, value = net(
            torch.as_tensor(obs), torch.as_tensor(groups), torch.as_tensor(masks)
        )
    return dist.probs[0], value[0].item()


def print_probs(net, env):
    probs, value = distribution(net, env)
    print(f"--------- probs (value {value:.3f}) --------------")
    ordered, indices = torch.sort(probs, descending=True)
    shown = []
    for prob, index in zip(ordered, indices):
        if prob == 0:
            break
        print(f"{len(shown)}: {env.describe(index.item())} {prob.item()*100:.2f}%")
        shown.append(index.item())
    print("------------------------------")
    return shown, probs


def main():
    parser = make_rlc_argparse(
        "probs", description="print the probability of executing each action"
    )
    parser.add_argument("checkpoint", type=str)
    parser.add_argument("--pretty-print", "-pp", action="store_true", default=False)
    parser.add_argument("--iterations", default=1, type=int)
    parser.add_argument("--seed", default=None, type=int)

    args = parser.parse_args()
    with load_program_from_args(args, optimize=True) as program:
        exit_on_invalid_env(program, lists_actions=False)
        env = GameEnv(program, seed=args.seed)
        net = PolicyValueNet.load(args.checkpoint, env.spec).eval()
        if args.pretty_print:
            os.system("cls||clear")
        for iteration in range(args.iterations):
            env.reset()
            i = 0
            while not env.is_done():
                if args.pretty_print:
                    os.system("cls||clear")
                print(f"---------- {i} : p{env.current_player()} ------------")
                if args.pretty_print:
                    env.pretty_print()
                else:
                    env.print()
                shown, probs = print_probs(net, env)

                index = None
                if args.pretty_print:
                    user_input = input()
                    if user_input.isnumeric() and int(user_input) < len(shown):
                        index = shown[int(user_input)]
                if index is None:
                    index = int(torch.multinomial(probs, 1).item())
                print(env.describe(index))
                env.step(index)
                i = i + 1

            print("final scores:", [float(x) for x in env.scores()])


if __name__ == "__main__":
    main()
