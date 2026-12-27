"""Clicks, looks and zooms in input_blocking.rl with pygame."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Theme, dispatch, draw, draw_tooltips, hover, look_at, window_size
from rlc.pygame_ui.base import grab, zoom_at

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="input blocking").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
TIP = (200, 200, 0)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme(), state)
    ctx.tooltip_delay = 0

    def frame(pos=None):
        surface = pygame.Surface(window_size(root, state.state, ctx, state))
        draw(surface, root, state.state, ctx, state)
        look_at(ctx, state, pos)
        marked = pos is not None and hover(surface, ctx, pos)
        if pos is not None:
            draw_tooltips(surface, ctx, pos)
        return surface, marked

    def press(pos, button=1):
        frame()
        return dispatch(ctx, state, pygame.event.Event(pygame.MOUSEBUTTONUP, pos=pos, button=button))

    def counts():
        return state.state.behind, state.state.inside

    def tip(pos):
        return bool(pygame.mask.from_threshold(frame(pos)[0], TIP, (2, 2, 2, 255)).count())

    # the button in the menu, the rest of the menu, and the board below it
    CHOICE, MENU, BOARD = (28, 28), (80, 80), (60, 150)
    assert press(CHOICE) and counts() == (0, 1)
    assert not press(MENU) and counts() == (0, 1)
    assert not press(MENU, 3) and state.state.open
    assert press(BOARD) and counts() == (1, 1)
    # nor does the mouse mark, look at or move what is behind it
    assert frame(CHOICE)[1] and not frame(MENU)[1] and frame(BOARD)[1]
    assert not tip(MENU) and tip(BOARD)
    assert not zoom_at(ctx, MENU, 2) and grab(ctx, MENU) is None
    assert zoom_at(ctx, BOARD, 2) and grab(ctx, BOARD) is ctx.views[0] and grab(ctx, MENU) is None
    # what does not show does not block
    assert press(BOARD, 3) and not state.state.open
    assert press(MENU) and counts() == (2, 1)
    assert tip(MENU) and grab(ctx, MENU) is ctx.views[0]
