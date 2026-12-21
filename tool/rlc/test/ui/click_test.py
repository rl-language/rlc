"""Generate and run a real UI and deliver clicks to the rendered rectangles."""
import os
import sys
from pathlib import Path

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Theme, dispatch, draw
from rlc.pygame_ui.events import validate_callbacks

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="click test").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
with load_program_from_args(args, optimize=True) as program:
    validate_callbacks(program.module, root.callbacks)
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme())
    surface = pygame.Surface((800, 800))
    draw(surface, root, state.state, ctx, state)
    assert len(ctx.targets) == 9
    callback = Path(source).name == "callback.rl"
    button = 3 if callback else 1
    for i, (_, handlers) in enumerate(ctx.targets):
        y, x = divmod(i, 3)
        assert handlers[button].args == ((y, x) if callback else (x, y))
    pos = ctx.targets[5][0].center  # column 2, row 1
    click = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=pos, button=button)
    rect = ctx.targets[5][0]
    pixel = (rect.centerx, rect.top + (2 if callback else 0))
    cue = ctx.theme.secondary if callback else ctx.theme.active
    assert surface.get_at(pixel)[:3] == cue
    assert dispatch(ctx, state, click)
    draw(surface, root, state.state, ctx, state)
    assert surface.get_at(pixel)[:3] != cue
    if callback:
        assert state.state.score == 12
    else:
        assert state.state.board.slots[1][2].value == 1
        assert state.state.score == 9
    assert not dispatch(ctx, state, click)
    state.reset()
    draw(surface, root, state.state, ctx, state)
    assert surface.get_at(pixel)[:3] == cue
    assert dispatch(ctx, state, click)
