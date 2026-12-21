#
# This file is part of the RLC project.
#
# RLC is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License version 2 as published by the Free Software Foundation.
#
# RLC is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with RLC. If not, see <https://www.gnu.org/licenses/>.
#
"""Shows a game in a pygame window, laid out by the classes that
stdlib/ui/python_classes.rl writes, with clicks or random legal actions."""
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
    return module.build()


def clickable(root, state):
    """Whether a widget of the first frame takes clicks."""
    import pygame
    from rlc.pygame_ui import Context, Theme, draw, window_size

    pygame.font.init()
    ctx = Context(Theme())
    draw(pygame.Surface(window_size(root, state.state, ctx)), root, state.state, ctx, state)
    return len(ctx.targets) != 0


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
        help="frames between random actions (default 0 when the interface takes clicks, otherwise 15)",
    )
    parser.add_argument("--fps", type=int, default=30)
    parser.add_argument("--seed", type=int, default=None)
    parser.add_argument(
        "--frames", type=int, default=None, help="stop after this many frames"
    )
    parser.add_argument(
        "--screenshot", default=None, help="save the last frame to this image file"
    )
    parser.add_argument(
        "--actions",
        action="store_true",
        help="show the list of legal actions, which the A key shows or hides",
    )
    args = parser.parse_args()

    # pygame is not a dependency of the rlc packages
    try:
        from rlc.pygame_ui import run
    except ModuleNotFoundError as error:
        if error.name != "pygame":
            raise
        parser.exit(1, "rlc-pygame needs pygame, install it with: pip install pygame\n")

    root = build_ui(args)
    with load_program_from_args(args, optimize=True) as program:
        state = program.start()
        if args.move_every is None:
            args.move_every = 0 if clickable(root, state) else 15
        step = None
        if args.move_every > 0:
            step = RandomPlayer(state, args.move_every, args.seed)
        surface = run(
            root,
            state,
            step=step,
            title=args.source_file,
            fps=args.fps,
            frames=args.frames,
            actions=args.actions,
        )
        if args.screenshot:
            import pygame

            pygame.image.save(surface, args.screenshot)


if __name__ == "__main__":
    main()
