"""Clicks the interface of reserved_names.rl, whose names are keywords."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui.base import ask
from rlc.pygame_ui import Context, Theme, dispatch, draw

source, stdlib = sys.argv[2:]
args = make_rlc_argparse("test", description="reserved names").parse_args(
    [source, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme())
    surface = pygame.Surface((800, 800))
    draw(surface, root, state.state, ctx, state)

    def click(node):
        event = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=node.rect.center, button=1)
        changed = dispatch(ctx, state, event)
        draw(surface, root, state.state, ctx, state)
        return bool(changed)

    tally = state.state.except_
    assert ask(state, ["with_", "can_with"], tally) is None
    square = next(node for node in ctx.targets if node.indices == (1, 2))
    assert click(square)
    assert tally.in_order[1][2].value == 1
    assert tally.global_ == 1

    add, illegal = (next(node for node in ctx.targets if getattr(node, "title", "") == title)
                    for title in ("Add", "Illegal"))
    assert click(add)
    assert tally.then == 20 and tally.delete == 1
    assert ask(state, ["with_", "can_with"], tally) == tally.with_() == 21
    # the precondition of typeof does not hold
    assert not click(illegal)
    assert state.state.lambda_ == 2
print("reserved names test passed")
