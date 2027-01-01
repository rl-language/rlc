"""Reload an imported layout after a move, including a failed edit."""
from concurrent.futures import ThreadPoolExecutor
from contextlib import redirect_stderr
from io import StringIO
from pathlib import Path
import os
import sys
from tempfile import TemporaryDirectory
from unittest.mock import patch

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import WatchUI
from rlc.pygame_ui import run

source, stdlib, includes = sys.argv[2:]
with TemporaryDirectory() as directory, ThreadPoolExecutor(max_workers=1) as pool:
    entry = Path(directory) / "game_ui.rl"
    entry.write_text("import layout\n")
    layout = Path(directory) / "layout.rl"
    original = Path(source).read_text()
    layout.write_text(original)
    args = make_rlc_argparse("test", description="watch test").parse_args(
        [str(entry), "-i", directory, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
    )
    watch = WatchUI(args, pool)
    root = watch.build().build()
    assert layout.resolve() in watch.times
    assert all(Path(stdlib).resolve() not in path.parents for path in watch.times)

    def edit(text):
        layout.write_text(text)
        watch.next_check = 0
        assert watch.poll() is None
        assert watch.pending is not None
        watch.pending.exception(timeout=30)

    with load_program_from_args(args, optimize=True) as program:
        state = program.start()
        state.step(state.legal_actions[0])
        position = state.as_byte_vector()
        widths = []

        def step():
            widths.append(pygame.display.get_surface().get_width())
            if len(widths) == 1:
                edit("invalid syntax !!!")
            elif len(widths) == 2:
                edit(original.replace("player ", "current player " * 8))

        with patch.object(pygame.display, "set_mode", wraps=pygame.display.set_mode) as setup:
            with redirect_stderr(StringIO()) as errors:
                run(root, state, step=step, frames=3, reload_ui=watch.poll)
            assert setup.call_count == 1, setup.call_args_list
        assert "generator pygame failed" in errors.getvalue()
        assert widths[0] == widths[1] < widths[2], (widths, errors.getvalue())
        assert state.as_byte_vector() == position


        # A changing list of actions can alternate between two widths every turn.
        widths.clear()
        sizes = [(500, 300), (600, 300), (500, 300), (600, 300)]
        with patch("rlc.pygame_ui.base.window_size", side_effect=sizes):
            run(root, state, step=lambda: widths.append(pygame.display.get_surface().get_width()), frames=3)
        assert widths == [500, 600, 600], widths
