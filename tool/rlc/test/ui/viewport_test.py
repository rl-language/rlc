"""Zooms, moves and clicks in viewport.rl with pygame."""
import os
import sys

os.environ["SDL_VIDEODRIVER"] = "dummy"
sys.path.insert(0, sys.argv[1])

import pygame
from command_line import load_program_from_args, make_rlc_argparse
from play_ui import build_ui
from rlc.pygame_ui import Context, Mouse, Theme, dispatch, draw, draw_tooltips, hover, look_at, window_size
from rlc.pygame_ui.base import place_of, reset_view, zoom_at
from rlc.pygame_ui.video import find_clicks

source, stdlib, includes = sys.argv[2:]
args = make_rlc_argparse("test", description="viewport").parse_args(
    [source, "-i", includes, "--stdlib", stdlib, "--rlc", "rlc"]
)
root = build_ui(args)
RED, GREEN, BLUE, BLACK, CARD = (200, 0, 0), (0, 150, 0), (0, 0, 200), (10, 10, 10), (0, 100, 100)
with load_program_from_args(args, optimize=True) as program:
    state = program.start()
    pygame.font.init()
    ctx = Context(Theme(), state)
    ctx.tooltip_delay = 0
    mouse = Mouse(ctx)
    time = [0]
    ctx.clock.now = lambda: time[0]

    def frame(pos=None, viewer=None):
        ctx.viewer = viewer
        surface = pygame.Surface(window_size(root, state.state, ctx, state))
        draw(surface, root, state.state, ctx, state)
        look_at(ctx, state, pos)
        if pos is not None:
            hover(surface, ctx, pos)
            draw_tooltips(surface, ctx, pos)
        return surface

    def colors(*places):
        surface = frame()
        return [tuple(surface.get_at(place))[:3] for place in places]

    def send(kind, pos, **more):
        event = pygame.event.Event(kind, pos=pos, **more)
        click = mouse.click(event)
        return click is not None and dispatch(ctx, state, click)

    def press(pos):
        down = send(pygame.MOUSEBUTTONDOWN, pos, button=1)
        up = send(pygame.MOUSEBUTTONUP, pos, button=1)
        return down or up

    def pull(start, by):
        """Drags in steps. Returns whether something was clicked."""
        x, y = start
        done = send(pygame.MOUSEBUTTONDOWN, start, button=1)
        for step in range(1, 5):
            done |= send(pygame.MOUSEMOTION, (x + by[0] * step // 4, y + by[1] * step // 4),
                         rel=(by[0] // 4, by[1] // 4), buttons=(1, 0, 0))
            frame()
        return done | send(pygame.MOUSEBUTTONUP, (x + by[0], y + by[1]), button=1)

    def finish():
        """Shows frames until the zoom is there."""
        while mouse.glide.view:
            time[0] += 16
            mouse.glide.step()
            frame()

    def marked():
        return state.state.marked

    # at first all of it shows, and there is nothing to drag or to make smaller
    corners = (12, 12), (204, 12), (12, 204), (204, 204)
    assert colors(*corners) == [RED, BLUE, GREEN, BLACK], colors(*corners)
    view, = ctx.views
    assert view.rect == (8, 8, 200, 200) and view.now == (0.5, (0, 0)) and not view.movable
    assert not zoom_at(ctx, (100, 100), 0.5)
    # and a click comes at once
    assert send(pygame.MOUSEBUTTONDOWN, (150, 50), button=1) and marked() == 1

    # what is under the mouse stays there
    assert zoom_at(ctx, (58, 58), 4)
    assert view.now[0] == 2 and view.now[1] == (75, 75)
    assert colors(*corners) == [RED] * 4
    assert not zoom_at(ctx, (58, 58), 2), "no larger than max_zoom"
    assert not zoom_at(ctx, (300, 100), 0.5), "not outside"

    # the wheel gets there over some frames, around the mouse
    reset_view(ctx, (58, 58))
    frame()
    time[0] = 0
    assert mouse.glide.zoom((58, 58), 2) and mouse.glide.zoom((58, 58), 2)
    assert view.now[0] == 0.5, "nothing before the first frame"
    seen = []
    while mouse.glide.view:
        time[0] += 16
        assert mouse.glide.step()
        frame()
        seen.append(view.now[0])
        assert all(abs(a + 50 / view.now[0] - 100) < 1e-6 for a in view.now[1]), view.now
    assert 10 < len(seen) < 40 and seen == sorted(set(seen)) and seen[-1] == 2, seen
    assert max(b / a for a, b in zip([0.5] + seen, seen)) < 1.5, seen
    assert not mouse.glide.zoom((58, 58), 2) and not mouse.glide.step()
    # and at once for those who want no animations
    ctx.clock.moving = False
    assert mouse.glide.zoom((58, 58), 0.5) and mouse.glide.step() and view.now[0] == 1 and not mouse.glide.view
    ctx.clock.moving = True
    zoom_at(ctx, (58, 58), 2)
    frame()

    # dragging moves it, no further than its border, and is no click
    assert not pull((180, 100), (-160, 0))
    assert view.now[1] == (155, 75) and marked() == 1
    assert colors((90, 100), (110, 100)) == [RED, BLUE]
    pull((180, 100), (-2000, -2000))
    assert view.now[1] == (300, 300)
    assert colors(*corners) == [BLACK] * 4
    pull((20, 20), (100, 100))
    assert view.now[1] == (250, 250)
    pull((20, 20), (160, 160))
    frame()
    # a click takes what the player sees, also when the mouse trembles
    assert view.now[1] == (170, 170)
    assert colors((60, 60), (80, 60), (60, 80), (80, 80)) == [RED, BLUE, GREEN, BLACK]
    assert press((60, 80)) and marked() == 2
    assert press((80, 60)) and marked() == 1
    # what is cut off takes no clicks: the tile goes on under the cards
    first, second = [node for node in ctx.targets if place_of(node).x > 208]
    assert press(first.rect.center) and marked() == 4
    assert not press((first.rect.x, 150)) and marked() == 4
    for node in ctx.targets[:4]:
        assert view.rect.contains(place_of(node)), place_of(node)

    # the mark under the mouse is inside the window
    plain, over = frame(), frame((100, 100))
    changed = [(x, y) for x in range(plain.get_width()) for y in range(plain.get_height())
               if plain.get_at((x, y)) != over.get_at((x, y))]
    assert changed and all(view.rect.collidepoint(place) for place in changed)

    # the click of a video is where the player sees the tile
    action = program.module.GameMark()
    action.x, action.y = 1, 0
    (place, button, _), = find_clicks(root, ctx, state, action)
    assert tuple(frame().get_at(place))[:3] == GREEN

    # two clicks on nothing show all of it again: nothing is legal at the end
    assert press((100, 150)) and marked() == 3 and state.is_done()
    frame()
    assert not press((100, 150)) and view.view is not None
    assert not press((100, 150))
    finish()
    assert view.view is None
    assert colors(*corners) == [RED, BLUE, GREEN, BLACK]

    # a tooltip only its owner sees, three times as large
    x, y = first.rect.center

    def around(viewer, place):
        mask = pygame.mask.from_threshold(frame(place, viewer), CARD, (2, 2, 2, 255))
        return [tuple(rect) for rect in mask.get_bounding_rects() if rect.y > 28]
    assert around(0, (x, y)) == [(x + 18, y + 18, 60, 60)], around(0, (x, y))
    assert around(0, second.rect.center) == [] and around(1, (x, y)) == [] and around(None, (x, y)) == []
    assert around(1, second.rect.center) != []
    assert around(0, (x, 150)) == []
