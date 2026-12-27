"""Draws the boxes of boxes.rl with pygame, and looks at its pieces."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, dispatch, draw, draw_tooltips, look_at, selected, theme_of, window_size

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="boxes").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
BACKGROUND, BOX, BORDER, CARD = (10, 20, 30), (40, 50, 60), (250, 0, 0), (0, 0, 200)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    theme = theme_of(root)
    assert theme.background == BACKGROUND and theme.text == (200, 210, 220)
    ctx = Context(theme, state)

    def frame():
        surface = pygame.Surface(window_size(root, state.state, ctx, state))
        draw(surface, root, state.state, ctx, state)
        return surface

    def is_at(surface, *colors):
        points = [(2, 2), (9, 9), (100, 8), (100, 60), (150, 60)]
        return [surface.get_at(point)[:3] for point in points] == list(colors)

    surface = frame()
    assert is_at(surface, BACKGROUND, BACKGROUND, BORDER, BOX, BOX)
    height = surface.get_height()
    first, second = ctx.targets
    assert surface.get_width() == 200 + 2 * theme.padding

    # the text continues on other lines, none wider than asked
    below = [y for y in range(8 + 80, height)
             if any(surface.get_at((x, y))[:3] != BACKGROUND for x in range(8, 208))]
    assert len(below) > 20, below
    assert not any(surface.get_at((x, y))[:3] != BACKGROUND
                   for x in range(8 + 150 + 1, 216) for y in range(8 + 80 + 1, height))

    # the mouse over a piece shows its card, which stays when it leaves
    assert look_at(ctx, state, second.rect.center) and selected(state, "looked") == 1

    # a tooltip comes when the mouse rests, and goes when it leaves
    def tooltip(surface, pos):
        draw_tooltips(surface, ctx, pos)
        green = [(x, y) for x in range(surface.get_width()) for y in range(surface.get_height())
                 if surface.get_at((x, y))[:3] == (0, 120, 0)]
        assert not any(surface.get_at(point)[:3] == (120, 0, 0) for point in green or [pos])
        return pygame.Rect(green[0], (len({x for x, _ in green}), len({y for _, y in green}))) if green else None

    x, y = second.rect.center
    targets = list(ctx.targets)
    assert tooltip(frame(), (x, y)) is None
    ctx.tooltip_delay = 0
    assert tooltip(frame(), (x, y)) == (x + 18, y + 18, 100, 60)

    # another one shows a secret, only to the player who may see it
    def sees_secret(viewer):
        ctx.viewer = viewer
        surface = frame()
        draw_tooltips(surface, ctx, (x, y))
        return any(surface.get_at((x + 18 + i, y + 18 + 1))[:3] == (200, 0, 200) for i in range(100))
    assert [sees_secret(viewer) for viewer in (1, 0, None)] == [True, False, False]

    # on the other side where there is no room, and always inside
    assert tooltip(frame(), (190, 200)) == (190 - 18 - 100, 200 - 18 - 60, 100, 60)
    assert ctx.targets == targets
    assert not look_at(ctx, state, second.rect.center) and not look_at(ctx, state, (2, 2))
    assert tooltip(frame(), (2, 2)) is None
    assert not look_at(ctx, state, None)
    surface = frame()
    assert surface.get_height() == height + theme.gap + 40
    assert surface.get_at((9, height))[:3] == CARD
    # a click still takes the piece, and not the hover
    for button, changes in ((2, False), (1, True)):
        event = pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=second.rect.center, button=button)
        assert dispatch(ctx, state, event) == changes
    assert state.state.pieces[1] == 1

    # no card for a piece that is gone
    dispatch(ctx, state, pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=first.rect.center, button=1))
    assert look_at(ctx, state, first.rect.center) and selected(state, "looked") == 0
    assert frame().get_height() == height
