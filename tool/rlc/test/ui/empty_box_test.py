"""Draws the board of empty_box.rl with pygame, and clicks on its empty squares."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, dispatch, draw, theme_of, window_size

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="empty boxes").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(theme_of(root), state)

    def frame():
        surface = pygame.Surface(window_size(root, state.state, ctx, state))
        draw(surface, root, state.state, ctx, state)
        return surface

    # two squares of 60 pixels, and no red box below them
    height = frame().get_height()
    assert height == 60 + 2 * ctx.theme.padding, height
    assert [target.rect.size for target in ctx.targets] == [(60, 60)] * 2
    for wanted in (1, 0):
        click = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=ctx.targets[wanted].rect.center, button=1)
        assert dispatch(ctx, state, click)
        assert state.state.board[wanted].value == 1
        frame()
    # the red box shows with the text inside
    assert frame().get_height() > height + 100
