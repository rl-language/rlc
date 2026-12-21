"""Check binding expressions against a live game after changing an element."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Theme, dispatch, draw

source, stdlib = sys.argv[2:]
args = make_rlc_argparse("test", description="expressions").parse_args(
    [source, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme())
    surface = pygame.Surface((300, 150))
    draw(surface, root, state.state, ctx, state)
    second = ctx.targets[1]
    action = second.action(state, 1)
    assert (action.id, action.column, action.angle) == (7, 2, 90)
    state.state.units[1].id = 10
    draw(surface, root, state.state, ctx, state)
    action = second.action(state, 1)
    assert (action.id, action.column, action.angle) == (10, 2, 90)
    assert dispatch(ctx, state, pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=second.rect.center, button=1))
    assert state.state.score == 102
