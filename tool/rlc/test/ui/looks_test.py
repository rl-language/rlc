"""Draws the colors, the boxes and the buttons of looks.rl with pygame."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Theme, draw, window_size

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="looks").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme(), state)
    surface = pygame.Surface(window_size(root, state.state, ctx, state))
    draw(surface, root, state.state, ctx, state)

    def near(x, y, color, most=3):
        found = surface.get_at((x, y))[:3]
        assert all(abs(a - b) <= most for a, b in zip(found, color)), (x, y, found, color)

    WHITE = ctx.theme.background

    # halves over white: a color, that of a function, a polygon and a box
    near(28, 28, (127, 127, 127))
    near(108, 28, (227, 127, 127))
    near(188, 28, (127, 127, 127))
    near(268, 28, (127, 227, 127))

    # from one color to the other, then a shadow, and nothing below it
    near(350, 9, (195, 0, 5), 6)
    near(350, 46, (5, 0, 195), 6)
    assert 120 < surface.get_at((350, 50))[0] < 235, surface.get_at((350, 50))
    near(350, 72, WHITE, 0)

    # in the middle of the row, whose highest is the button with round corners
    button, = ctx.targets
    middle = button.rect.centery
    near(28, middle, (0, 0, 255), 0)
    near(74, middle, (255, 0, 0), 0)
    near(74, middle - 8, WHITE, 0)
    near(74, middle + 8, WHITE, 0)
    near(28, middle - 27, WHITE, 0)
    near(button.rect.x + 6, middle, (200, 100, 0), 0)
    near(button.rect.x + 1, button.rect.y + 1, WHITE, 0)
