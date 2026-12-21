#
# This file is part of the RLC project.
#
# RLC is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License version 2 as published by the Free Software Foundation.
#
# RLC is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with RLC. If not, see <https://www.gnu.org/licenses/>.
#
"""Shows a game in a pygame window, laid out by the generators of
stdlib/ui/pygame.rl, with clicks or random legal actions."""
import random

from command_line import load_program_from_args, make_rlc_argparse
from rlc import generate_module, stdlib_file


def build_ui(args):
    """Runs the generators of the game with the interpreter and returns the
    root widget they describe."""
    entry = stdlib_file("ui/pygame_entry.rl", args.rlc, args.stdlib)
    module = generate_module(
        "ui_tree",
        [args.source_file, entry],
        "emit_ui",
        rlc_compiler=args.rlc,
        rlc_includes=list(args.include),
        stdlib=args.stdlib,
    )
    root = module.build()
    root.callbacks = getattr(module.build, "callbacks", None)
    return root


class RandomPlayer:
    """Plays a random legal action every move_every calls, and starts a new
    game when one ends."""

    def __init__(self, state, move_every, seed=None):
        self.state = state
        self.move_every = max(1, move_every)
        self.random = random.Random(seed)
        self.calls = 0

    def __call__(self):
        self.calls += 1
        if self.calls % self.move_every != 0:
            return
        if self.state.is_done():
            self.state.reset()
            return
        actions = self.state.legal_actions
        if actions:
            self.state.step(self.random.choice(actions))


def main():
    parser = make_rlc_argparse("rlc-pygame", description="shows a game with pygame")
    parser.add_argument(
        "--move-every",
        type=int,
        default=None,
        help="frames between random actions (default 0 with handlers, otherwise 15)",
    )
    parser.add_argument("--fps", type=int, default=30)
    parser.add_argument("--seed", type=int, default=None)
    parser.add_argument(
        "--frames", type=int, default=None, help="stop after this many frames"
    )
    parser.add_argument(
        "--screenshot", default=None, help="save the last frame to this image file"
    )
    args = parser.parse_args()

    # pygame is not a dependency of the rlc packages
    try:
        from rlc.pygame_ui import run
        from rlc.pygame_ui.events import validate_callbacks
    except ModuleNotFoundError as error:
        if error.name != "pygame":
            raise
        parser.exit(1, "rlc-pygame needs pygame, install it with: pip install pygame\n")

    root = build_ui(args)
    with load_program_from_args(args, optimize=True) as program:
        if root.callbacks is not None:
            validate_callbacks(program.module, root.callbacks)
        if args.move_every is None:
            args.move_every = 0 if root.callbacks is not None else 15
        state = program.start()
        step = None
        if args.move_every > 0:
            step = RandomPlayer(state, args.move_every, args.seed)
        surface = run(
            root,
            lambda: state.state,
            step=step,
            state=state,
            title=args.source_file,
            fps=args.fps,
            frames=args.frames,
        )
        if args.screenshot:
            import pygame

            pygame.image.save(surface, args.screenshot)


if __name__ == "__main__":
    main()
