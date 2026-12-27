"""Plays the glides of glides.rl with pygame, with a clock of its own."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Theme, dispatch, draw, window_size

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="glides").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme(), state)
    now = 0
    ctx.clock.now = lambda: now

    def frame(time):
        global now
        now = time
        surface = pygame.Surface(window_size(root, state.state, ctx, state))
        draw(surface, root, state.state, ctx, state)
        return surface

    def at(surface, x, y):
        return surface.get_at((8 + x, 8 + y))[:3]

    def move():
        button, = ctx.targets
        assert dispatch(ctx, state, pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=button.rect.center, button=1))

    TABLE, BLUE, RED, WHITE = (10, 90, 20), (0, 0, 200), (200, 0, 0), ctx.theme.background
    BANNER = tuple(pygame.Color("orange"))[:3]

    surface = frame(0)
    pieces, spots = ctx.animations
    assert at(surface, 20, 20) == BLUE and at(surface, 20, 60) == RED
    assert at(surface, 20, 90) == BANNER and at(surface, 32, 144) == (255, 0, 0)
    # without a Tinted, tint is the usual color
    assert at(surface, 200, 144) == ctx.theme.cell

    # it leaves from where it was, while the color changes at once
    move()
    surface = frame(0)
    assert at(surface, 20, 20) == BLUE and at(surface, 20, 90) == WHITE

    # in the middle, while the one of the Scatter has arrived
    surface = frame(100)
    assert at(surface, 60, 20) == BLUE and at(surface, 20, 20) == TABLE and at(surface, 20, 60) == RED
    assert at(surface, 102, 144) == (255, 0, 0)
    assert pieces.playing == [0] and spots.playing == []

    # a move that leaves it where it goes does not stop it
    move()
    assert at(frame(100), 60, 20) == BLUE
    assert at(frame(200), 100, 20) == BLUE and not pieces.playing

    # on the way back it turns where it is
    move()
    frame(200)
    surface = frame(250)
    assert at(surface, 87, 20) == BLUE and at(surface, 100, 20) == TABLE
    move()
    assert at(frame(250), 87, 20) == BLUE
    assert at(frame(500), 100, 20) == BLUE

    # without animations it is there at once
    move()
    frame(500)
    ctx.clock.moving = False
    move()
    assert at(frame(500), 20, 20) == BLUE and not pieces.playing
