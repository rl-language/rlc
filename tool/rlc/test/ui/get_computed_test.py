"""Click the elements of lists that functions return."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Theme, dispatch, draw

source, stdlib = sys.argv[2:]
args = make_rlc_argparse("test", description="get_computed").parse_args(
    [source, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme())
    surface = pygame.Surface((300, 150))
    for count in (3, 5):
        state.state.count = count
        draw(surface, root, state.state, ctx, state)
        numbers = [target.action(state, 1).number for target in ctx.targets]
        assert numbers == [first * count + i for first in (10, 20, 30) for i in (0, 1)]
    target = ctx.targets[3]
    assert dispatch(ctx, state, pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=target.rect.center, button=1))
    assert state.state.count == 101
