"""Plays the animations of animations.rl with pygame, with a clock of its own."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Theme, dispatch, draw, window_size
from rlc.pygame_ui.base import animate

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="animations").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
TABLE, BULLET, SHELL, BLAST = (10, 90, 20), (250, 200, 0), (0, 0, 200), (240, 80, 0)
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

    def shoot():
        button, = ctx.targets
        assert dispatch(ctx, state, pygame.event.Event(pygame.MOUSEBUTTONDOWN, pos=button.rect.center, button=1))

    # nothing plays before a click, nor without animate
    frame(0)
    shoot()
    assert not any(animation.playing for animation in ctx.animations)
    state = program.start()
    animate(ctx, state)

    frame(0)
    shots, points = ctx.animations
    shoot()
    assert state.state.hits == 1 and len(shots.playing) == 2 and len(points.playing) == 1
    surface = frame(0)
    # the shell is over the bullet where both start
    assert at(surface, 10, 50) == at(surface, 10, 80) == SHELL
    # the click is under the animations
    assert len(ctx.targets) == 1

    # in the middle of the line, with the shell above
    surface = frame(200)
    assert at(surface, 50, 50) == BULLET and at(surface, 50, 10) == SHELL and at(surface, 10, 50) == TABLE
    text, = [node for node, _ in points.shown]
    label = text.shown[0][0].shown[0][0]
    # the function read the game before the shot
    assert label.text(points.shown[0][1].text) == "-20"
    assert label.rect.center == (98, 8 + 40 - 30 * 200 // 800), label.rect

    # another shot while the first ones play
    now = 300
    shoot()
    assert len(shots.playing) == 4 and len(points.playing) == 2

    # the blast of the first ones grows where they arrived
    surface = frame(500)
    assert at(surface, 90, 45) == BLAST and at(surface, 74, 50) == TABLE
    assert at(surface, 50, 50) == BULLET
    surface = frame(590)
    assert at(surface, 74, 50) == BLAST

    # each ends on its own
    frame(650)
    assert len(shots.playing) == 2
    surface = frame(2000)
    assert not shots.playing and not points.playing and at(surface, 90, 50) == TABLE

    # no shots while the precondition does not hold
    shoot()
    assert state.is_done() and not shots.playing and len(points.playing) == 1

    # an action as programs and chance choose it
    state = program.start()
    animate(ctx, state)
    frame(3000)
    chosen = program.module.AnyGameAction()
    shot = program.module.GameShoot()
    shot.damage = 1
    chosen.assign(shot)
    state.step(chosen)
    assert len(shots.playing) == 2 and len(points.playing) == 1
