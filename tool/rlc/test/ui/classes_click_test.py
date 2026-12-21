"""Generate the class based UI of tic-tac-toe, draw it and deliver clicks,
checking the same behaviour as click_test.py does for the widget tree."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from rlc import generate_module, stdlib_file
from rlc.pygame_ui.base import Context, Theme, dispatch, draw

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="class click test").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
entry = stdlib_file("ui/pygame_classes_entry.rl", args.rlc, args.stdlib)
module = generate_module(
    "classes_ui", [args.source_file, entry], "emit_ui",
    rlc_compiler=args.rlc, rlc_includes=list(args.include), stdlib=args.stdlib,
)
root = module.build()
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme())
    surface = pygame.Surface((800, 800))
    draw(surface, root, state.state, ctx, state)
    assert len(ctx.targets) == 9
    for i, node in enumerate(ctx.targets):
        y, x = divmod(i, 3)
        assert node.indices == (y, x)
        action = node.action(state, 1)
        assert (action.x.value, action.y.value) == (x, y)
    rect = ctx.targets[5].rect  # column 2, row 1
    pixel = (rect.centerx, rect.top)
    assert surface.get_at(pixel)[:3] == ctx.theme.active
    click = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=rect.center, button=1)
    assert dispatch(ctx, state, click)
    draw(surface, root, state.state, ctx, state)
    assert surface.get_at(pixel)[:3] != ctx.theme.active
    assert state.state.board.slots[1][2].value == 1
    assert state.state.score == 9
    assert not dispatch(ctx, state, click)
    state.reset()
    draw(surface, root, state.state, ctx, state)
    assert surface.get_at(pixel)[:3] == ctx.theme.active
    assert dispatch(ctx, state, click)
print("class click test passed")
