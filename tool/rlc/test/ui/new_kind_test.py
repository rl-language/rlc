"""Draws and clicks the bar of new_kind.rl with pygame."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Theme, dispatch, draw, window_size

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="new kind").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme(), state)

    def frame():
        surface = pygame.Surface(window_size(root, state.state, ctx, state))
        draw(surface, root, state.state, ctx, state)
        return surface

    green = pygame.Color("green4")[:3]
    assert frame().get_at((80, 14))[:3] == green
    click = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=(80, 14), button=1)
    assert dispatch(ctx, state, click) and state.state.health == 5
    surface = frame()
    assert surface.get_at((40, 14))[:3] == green
    assert surface.get_at((80, 14))[:3] == ctx.theme.cell
