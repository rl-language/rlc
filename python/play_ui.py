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
stdlib/ui/interface.rl writes, with clicks or random legal actions."""
from concurrent.futures import ThreadPoolExecutor
import os
import random
from pathlib import Path
from tempfile import TemporaryDirectory
from time import monotonic
from types import ModuleType

from command_line import load_program_from_args, make_rlc_argparse
from rlc import generate, generate_module, load_generated_module, stdlib_file


def build_module(args, dependencies=None):
    """Load the UI and optionally collect the files used to generate it."""
    if getattr(args, "ui", None) is not None:
        if dependencies is None:
            return load_generated_module("ui_tree", args.ui)
        path = Path(args.ui).absolute()
        dependencies.add(path)
        # A same-size edit within one second can hit stale Python bytecode.
        source = path.read_bytes()
    else:
        entry = "pygame_editor" if getattr(args, "editor", False) else "pygame"
        options = dict(sources=[args.source_file], entry=entry, rlc_compiler=args.rlc,
                       rlc_includes=list(args.include), stdlib=args.stdlib,
                       extra_rlc_args=[f"--action={args.action}"])
        if dependencies is None:
            return generate_module("ui_tree", **options)
        options["extra_rlc_args"].append("--MD")
        with TemporaryDirectory() as directory:
            path = Path(directory) / "ui_tree.py"
            source = generate(output=path, **options)
            stdlib = stdlib_file(".", args.rlc, args.stdlib).resolve()
            # MultiFileParser writes one absolute path per continuation line.
            files = Path(str(path) + ".dep").read_text()[len(str(path)) + 1:]
            for line in files.splitlines():
                name = line.rstrip(" \\").strip()
                if name and stdlib not in Path(name).parents:
                    dependencies.add(Path(name))

    module = ModuleType("ui_tree")
    module.__file__ = str(path)
    exec(compile(source, str(path), "exec"), vars(module))
    return module


def modified(path):
    try:
        return path.stat().st_mtime_ns
    except OSError:
        return None


class WatchUI:
    """Compile one replacement at a time, keeping edits made during a build."""
    def __init__(self, args, pool):
        self.args = args
        self.pool = pool
        self.pending = None
        self.next_check = 0
        self.times = {}

    def build(self):
        files = set()
        module = build_module(self.args, files)
        self.times = {path: self.times[path] if path in self.times else modified(path)
                      for path in files}
        return module

    def poll(self):
        if self.pending is not None:
            if self.pending.done():
                future, self.pending = self.pending, None
                return future.result().build()
            return None
        now = monotonic()
        if now >= self.next_check:
            self.next_check = now + 0.25
            times = {path: modified(path) for path in self.times}
            if times != self.times:
                self.times = times
                self.pending = self.pool.submit(self.build)
        return None


def build_ui(args):
    """The root widget of the interface of the game."""
    return build_module(args).build()


def clickable(module):
    """Whether a widget of the interface takes clicks."""
    return any(isinstance(entry, type) and entry.__module__ == module.__name__
               and any(getattr(entry, "buttons", ())) for entry in vars(module).values())


def checkpoint_player(program, path, seed=None):
    """The player of a network that rlc-learn trained."""
    from ml.ppo.agents import ModelAgent, observe_batch
    from ml.ppo.env import GameEnv
    from ml.ppo.model import PolicyValueNet

    env = GameEnv(program, seed=seed, auto_chance=False)
    agent = ModelAgent(PolicyValueNet.load(path, env.spec).eval())

    def choose(state):
        env.state.state = state.state
        env.forget()
        action = None
        # the network has to pick the bytes of some actions
        while action is None:
            observed = observe_batch([env], [0], [env.current_player()])
            action = env.pick(int(agent.act(*observed)[0][0]))
        return action

    return choose


def function_player(where):
    """The function that where names, as in bots/greedy.py:choose."""
    from importlib.util import module_from_spec, spec_from_file_location

    path, name = where.rsplit(":", 1)
    spec = spec_from_file_location("player_" + os.path.basename(path)[:-3], path)
    module = module_from_spec(spec)
    spec.loader.exec_module(module)
    return getattr(module, name)


def parse_players(parser, given):
    """The text after = of each --player N=WHO, by seat."""
    players = {}
    for text in given:
        seat, _, who = text.partition("=")
        if not seat.isdigit() or not who:
            parser.error(f"--player expects N=random, N=rl:FUNCTION, N=FILE.py:FUNCTION or N=CHECKPOINT, not {text}")
        if int(seat) in players:
            parser.error(f"player {seat} is given twice")
        players[int(seat)] = who
    return players


def make_player(program, who, seed=None):
    if who == "random":
        generator = random.Random(seed)
        return lambda state: generator.choice(state.legal_actions)
    if who.startswith("rl:"):
        from rlc.pygame_ui import rulebook_player

        try:
            return rulebook_player(program.module, who[3:], seed)
        except ValueError as error:
            raise SystemExit(f"rlc-pygame: {error}")
    if ".py:" in who:
        return function_player(who)
    return checkpoint_player(program, who, seed)


def only_human(module, players):
    """The seat left when all others are played by a program, or None."""
    count = getattr(module, "get_num_players", None)
    seats = set(range(1 if count is None else int(count()))) - set(players)
    return seats.pop() if players and len(seats) == 1 else None


def parse_viewer(text):
    return text if text == "all" else int(text)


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


def save_screenshot(surface, path):
    if path:
        import pygame

        pygame.image.save(surface, path)


def main():
    parser = make_rlc_argparse("rlc-pygame", description="shows a game with pygame")
    parser.add_argument(
        "--ui",
        default=None,
        metavar="FILE.py",
        help="the interface that rlc GAME.rl --interpret=pygame -o FILE.py wrote, "
        "instead of generating it. A source file that is a python wrapper needs it",
    )
    parser.add_argument("--hotseat", action="store_true", help="cover private turns until the next player confirms")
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
        "--video",
        default=None,
        metavar="FILE.mp4",
        help="write a whole game to this video instead of opening a window, with the program ffmpeg. "
        "The seats without a --player play at random",
    )
    parser.add_argument(
        "--show-clicks",
        action="store_true",
        help="show in the --video the mouse that clicks what a person would for each move",
    )
    parser.add_argument(
        "--actions",
        action="store_true",
        help="show the list of legal actions, which the A key shows or hides",
    )
    parser.add_argument(
        "--player",
        action="append",
        default=[],
        metavar="N=WHO",
        help="who plays the seat N: random, rl:FUNCTION for a function of the game that takes the "
        "Game, the player and a random Int and returns an AnyGameAction, FILE.py:FUNCTION for a function from the state to one "
        "of its legal_actions, or a checkpoint of rlc-learn. The other seats are played with the mouse",
    )
    parser.add_argument(
        "--delay",
        type=int,
        default=15,
        help="frames before a move of chance or of a --player",
    )
    parser.add_argument(
        "--no-chance",
        action="store_true",
        help="choose the outcomes of chance with the mouse instead of at random",
    )
    parser.add_argument("--no-animations", action="store_true", help="do not show the animations of the game")
    parser.add_argument(
        "--viewer",
        type=parse_viewer,
        default=None,
        metavar="N",
        help="the player whose hidden information is shown, or all (default the only seat played "
        "with the mouse when the others have a --player, otherwise none)",
    )
    parser.add_argument(
        "--assets",
        default=None,
        help="the directory of the pictures (default that of the source file)",
    )
    parser.add_argument("--editor", action="store_true",
                        help="hold Ctrl to inspect widgets and click to open their RLC rules")
    parser.add_argument("--no-watch", dest="watch", action="store_false",
                        help="disable automatic UI reload when source files change")
    args = parser.parse_args()
    if args.editor and (args.video is not None or args.ui is not None):
        parser.error("--editor requires an interactive window generated from RLC source")
    if args.source_file.endswith(".py") and args.ui is None:
        parser.error("a python wrapper does not contain the interface, give the one of the same game with --ui FILE.py")
    players = parse_players(parser, args.player)
    if args.hotseat and (args.viewer is not None or args.move_every):
        parser.error("--hotseat controls the viewer and requires manual turns")
    if players and args.move_every:
        parser.error("--move-every plays every seat, so it cannot be used with --player")
    if args.show_clicks and args.video is None:
        parser.error("--show-clicks is for a --video")
    if args.video is not None and (args.hotseat or args.actions or args.move_every or args.no_chance):
        parser.error("nobody is at the mouse in a --video, so it cannot be used with "
                     "--hotseat, --actions, --move-every or --no-chance")
    if args.video is not None and args.fps < 1:
        parser.error("a --video needs an --fps of at least 1")

    with ThreadPoolExecutor(max_workers=1) as pool:
        play(args, parser, players, pool)


def play(args, parser, players, pool):
    # pygame is not a dependency of the rlc packages
    try:
        from rlc.pygame_ui import Players, run
    except ModuleNotFoundError as error:
        if error.name != "pygame":
            raise
        parser.exit(1, "rlc-pygame needs pygame, install it with: pip install pygame\n")
    if args.video is not None:
        from rlc.pygame_ui import video

        # now, and not after the game is compiled
        try:
            video.find_ffmpeg()
        except RuntimeError as error:
            parser.exit(1, f"rlc-pygame: {error}\n")

    watch = WatchUI(args, pool) if args.watch and args.video is None else None
    scene = pool.submit(watch.build) if watch else pool.submit(build_module, args)
    program = load_program_from_args(args, optimize=True, parallel=True)
    interface = scene.result()
    with program:
        state = program.start()
        viewer = args.viewer
        if viewer is None:
            viewer = only_human(program.module, players)
        assets = args.assets
        if assets is None:
            assets = os.path.dirname(os.path.abspath(args.source_file))
        if args.video is not None:
            seats = {seat: make_player(program, who, args.seed) for seat, who in players.items()}
            try:
                surface = video.record(
                    interface.build(), state, args.video, seats, fps=args.fps, delay=args.delay,
                    frames=args.frames, clicks=args.show_clicks, viewer=args.viewer, assets=assets,
                    seed=args.seed, animations=not args.no_animations,
                )
            except RuntimeError as error:
                raise SystemExit(f"rlc-pygame: {error}")
            save_screenshot(surface, args.screenshot)
            return
        if args.hotseat:
            if not hasattr(program.module, "get_current_player"):
                parser.error("--hotseat requires get_current_player(Game)")
            args.move_every = 0
        if args.move_every is None:
            args.move_every = 0 if players or clickable(interface) else 15
        step = turns = None
        if args.move_every > 0:
            step = RandomPlayer(state, args.move_every, args.seed)
        else:
            seats = {seat: make_player(program, who, args.seed) for seat, who in players.items()}
            turns = Players(state, seats, args.delay, args.seed, chance=not args.no_chance)
        surface = run(
            interface.build(),
            state,
            step=step,
            title=args.source_file,
            fps=args.fps,
            frames=args.frames,
            actions=args.actions,
            viewer=viewer,
            assets=assets,
            players=turns,
            hotseat=args.hotseat,
            editor_mode=args.editor,
            reload_ui=watch.poll if watch else None,
            animations=not args.no_animations,
        )
        save_screenshot(surface, args.screenshot)


if __name__ == "__main__":
    main()
