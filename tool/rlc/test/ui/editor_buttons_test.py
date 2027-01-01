"""Both inspection clicks should reach the list that generated each button."""
import os
from pathlib import Path
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Theme, draw, editor, window_size
from rlc.pygame_ui.base import Button, ContentButton

source, stdlib = sys.argv[2:]
args = make_rlc_argparse("test", description="inspect buttons").parse_args(
    [source, "--stdlib", stdlib, "--rlc", "rlc"]
)
args.editor = True
root = build_ui(args)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme())
    ctx.inspectable = []
    surface = pygame.Surface(window_size(root, state.state, ctx, state))
    draw(surface, root, state.state, ctx, state)
    lines = Path(source).read_text().splitlines()
    destinations = set()
    for button in ctx.targets:
        if not isinstance(button, (Button, ContentButton)):
            continue
        for pos in (button.rect.center, button.rect.midleft):
            for event in (False, True):
                node, location = editor.target(ctx, pos, event)
                assert node is button, (pos, node, button)
                file, line, column = location.rsplit(":", 2)
                assert Path(file).samefile(source)
                code = lines[int(line) - 1][int(column) - 1:]
                assert code.startswith(("ActionButtons<", "LegalButtons<")), code
                assert button.ui_source[0] in code, code
                destinations.add(location)
    assert len(destinations) == 2, destinations
