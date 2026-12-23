"""Draws and clicks the shapes of shapes.rl with pygame."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Theme, dispatch, draw, window_size

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="shapes").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
TABLE = (10, 90, 20)
BLUE = pygame.Color("blue")[:3]
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    theme = Theme()
    ctx = Context(theme, state)

    def frame():
        surface = pygame.Surface(window_size(root, state.state, ctx, state))
        draw(surface, root, state.state, ctx, state)
        return surface

    def colors(surface, rect):
        return {surface.get_at((x, y))[:3] for x in range(rect.left, rect.right)
                for y in range(rect.top, rect.bottom)}

    def click(pos):
        return dispatch(ctx, state, pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=pos, button=1))

    surface = frame()
    disc, framed = ctx.targets
    assert disc.rect.size == (60, 60) and disc.radius == 30, disc.rect
    corner = disc.rect.move(1, 1).topleft
    assert surface.get_at(corner)[:3] == TABLE
    assert surface.get_at((disc.rect.centerx, disc.rect.top + 5))[:3] == BLUE
    # the number is at the center, in the color of the theme
    middle = pygame.Rect(0, 0, 20, 20)
    middle.center = disc.rect.center
    assert theme.text in colors(surface, middle)

    # the triangle, and the table beside it
    left, top = disc.rect.topleft
    assert surface.get_at((left + 80, top + 90))[:3] == (120, 80, 40)
    assert surface.get_at((left + 95, top + 80))[:3] == TABLE

    # a click is legal on both, and only the one that is not Unmarked says it
    assert theme.active not in colors(surface, disc.rect)
    assert theme.active in colors(surface, framed.rect)
    # the text of the Style is red on the background of a button
    assert {(200, 0, 0), theme.cell} <= colors(surface, framed.rect)
    # without a color a Filled has that of a cell
    assert surface.get_at((framed.rect.right + theme.gap + 1, framed.rect.top + 1))[:3] == theme.cell

    # the disc shrinks, and is gone when its radius cannot be computed
    where = disc.rect.center
    assert click(where) and state.state.piece.wounds == 2
    frame()
    assert disc.rect.size == (40, 40), disc.rect
    assert click(disc.rect.center) and frame() and click(disc.rect.center)
    surface = frame()
    assert state.state.piece.wounds == 0 and ctx.targets == [framed]
    assert surface.get_at(where)[:3] == TABLE
    assert surface.get_at((left + 80, top + 90))[:3] == TABLE

    # the button is drawn in a shade once it is not legal
    while not state.is_done():
        assert click(framed.rect.center)
        surface = frame()
    assert state.state.words == 5
    assert theme.active not in colors(surface, framed.rect)
