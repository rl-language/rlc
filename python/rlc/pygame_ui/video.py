"""Writes a game that programs play to a video, without a window, and shows
the clicks that a person would have made for the same moves. The frames go to
the program ffmpeg, which is the only thing this needs besides pygame."""
import ctypes
import random
import shutil
import subprocess

import pygame

from .base import (
    CHANCE, Context, Pictures, active_action, animate, circle, current_player, draw, hit, moment, place_of,
    prepare, selection, theme_of, window_size,
)

# how long the end of the game stays, in seconds
END = 2
# the ring of a click grows before it and stays after it, in seconds
RING, RING_AFTER = 0.15, 0.2
RING_SIZE = 24


def find_ffmpeg():
    """The path of ffmpeg, or a RuntimeError when it is not installed."""
    path = shutil.which("ffmpeg")
    if path is None:
        raise RuntimeError("a video needs the program ffmpeg, which is not installed or not in PATH")
    return path


class Film:
    """A video file, whose size is that of its first frame. A larger frame is
    shrunk to fit, and a smaller one is in the corner."""

    def __init__(self, path, size, fps, background):
        self.canvas = pygame.Surface([length + length % 2 for length in size], 0, 32)
        self.background = background
        self.path = path
        # the colors that most players can show, except for pictures
        colors = [] if path.lower().endswith((".gif", ".png")) else ["-pix_fmt", "yuv420p"]
        self.ffmpeg = subprocess.Popen(
            [find_ffmpeg(), "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24",
             "-s", "{}x{}".format(*self.canvas.get_size()), "-r", str(fps), "-i", "-", *colors, path],
            stdin=subprocess.PIPE, stderr=subprocess.PIPE)
        self.frames = 0

    def fit(self, surface):
        """The frame with surface in it, as bytes."""
        width, height = self.canvas.get_size()
        scale = min(1, width / surface.get_width(), height / surface.get_height())
        if scale < 1:
            surface = pygame.transform.smoothscale(
                surface, (int(surface.get_width() * scale), int(surface.get_height() * scale)))
        self.canvas.fill(self.background)
        self.canvas.blit(surface, (0, 0))
        return pygame.image.tobytes(self.canvas, "RGB")

    def write(self, frame):
        try:
            self.ffmpeg.stdin.write(frame)
        except BrokenPipeError:
            self.close()
        self.frames += 1

    def close(self):
        """Ends the file, or raises RuntimeError with what ffmpeg says."""
        _, errors = self.ffmpeg.communicate()
        if self.ffmpeg.returncode != 0:
            raise RuntimeError(f"ffmpeg could not write {self.path}: {errors.decode(errors='replace').strip()}")

    def abandon(self):
        self.ffmpeg.kill()
        self.ffmpeg.communicate()


# ---- the click that makes a move


def same_value(first, second):
    """Whether two values of the game are equal, field by field."""
    if type(first) is not type(second):
        return False
    if isinstance(first, ctypes.Structure):
        return all(same_value(getattr(first, name), getattr(second, name))
                   for name, *_ in first._fields_ if name != "_empty")
    if isinstance(first, ctypes.Array):
        return all(map(same_value, first, second))
    return first == second


def outcome(state, change):
    """The bytes of the game after change, and what is selected then. Both
    are left as they were."""
    before, chosen = state.state, dict(selection(state))
    state.state = before.clone()
    try:
        change()
        return state.as_byte_vector(), dict(selection(state))
    finally:
        state.state = before
        selection(state).clear()
        selection(state).update(chosen)


def reachable(ctx, state):
    """What can be clicked in the last frame, as (position, button, effect),
    each where nothing else takes the click."""
    for node in reversed(ctx.targets):
        # 0 is the mouse without a button
        for button in filter(None, node.buttons):
            effect = prepare(state, node, button)
            if effect is None:
                continue
            x, y, width, height = place_of(node)
            for right, down in ((2, 2), (1, 1), (3, 1), (1, 3), (3, 3)):
                place = (x + width * right // 4, y + height * down // 4)
                if hit(ctx, place, button, state)[0] is node:
                    yield place, button, effect
                    break


def find_clicks(root, ctx, state, action, steps=2):
    """The clicks that make action from the last frame, as a list of
    (position, button, effect), or None. All but the last one only select
    something, and there are at most steps."""
    wanted = active_action(action)
    found = list(reachable(ctx, state))
    for click in found:
        if not callable(click[2]) and same_value(active_action(click[2]), wanted):
            return [click]
    calls = [click for click in found if callable(click[2])]
    if not calls:
        return None
    goal, _ = outcome(state, lambda: state.module.apply(action, state.state))
    start, chosen = state.as_byte_vector(), dict(selection(state))
    selecting = []
    for click in calls:
        game, choice = outcome(state, click[2])
        if game == goal:
            return [click]
        if game == start and choice != chosen and choice not in [known for _, known in selecting]:
            selecting.append((click, choice))
    if steps < 2:
        return None
    try:
        for click, choice in selecting:
            selection(state).clear()
            selection(state).update(choice)
            paint(root, ctx, state)
            others = find_clicks(root, ctx, state, action, steps - 1)
            if others is not None:
                return [click] + others
    finally:
        selection(state).clear()
        selection(state).update(chosen)
        paint(root, ctx, state)
    return None


# ---- the film


def paint(root, ctx, state):
    surface = pygame.Surface(window_size(root, state.state, ctx, state))
    draw(surface, root, state.state, ctx, state)
    return surface


def draw_mouse(surface, pos, ring, color):
    """The arrow of the mouse, inside of a ring while it clicks."""
    x, y = map(int, pos)
    if ring:
        # a dark line around it, to be seen over any color
        circle(surface, "black", (x, y), ring + 2, 8)
        circle(surface, color, (x, y), ring, 4)
    arrow = [(x + right, y + down) for right, down in
             ((0, 0), (0, 21), (5, 16), (9, 25), (13, 23), (9, 15), (16, 15))]
    pygame.draw.polygon(surface, "white", arrow)
    pygame.draw.polygon(surface, "black", arrow, 2)


def record(root, state, path, seats, fps=30, delay=15, frames=None, clicks=False, viewer=None,
           assets=".", seed=None, animations=True, theme=None):
    """Writes the game of state to the video path, until it ends or, when
    given, for frames frames, and returns the last one. seats are the
    programs that play, by seat, as in Players: one that is not given plays at
    random. Each move comes after delay frames. With clicks the mouse
    goes in the meantime where a person would click for the move, unless
    chance makes it or it takes more than two clicks."""
    theme = theme or theme_of(root)
    pygame.font.init()
    ctx = Context(theme, state, viewer, Pictures(assets))
    film = None
    # the time of the film, and not that of who waits for it
    ctx.clock.now = lambda: film.frames * 1000 // fps if film else 0
    if animations:
        animate(ctx, state)
    generator = random.Random(seed)
    chance = lambda state: generator.choice(state.legal_actions)

    def turn():
        """The program that has the turn. What a player can click is marked
        when the clicks are shown."""
        player = current_player(state)
        state.busy = not clicks or player in (CHANCE, None)
        return seats.get(player, chance)

    turn()
    surface = paint(root, ctx, state)
    last, frame = moment(state), None
    mouse = tuple(length * 3 // 4 for length in surface.get_size())
    try:
        film = Film(path, surface.get_size(), fps, theme.background)

        def full():
            return frames is not None and film.frames >= frames

        def show(ring=0, color=None):
            """Writes a frame, drawn again only if something changed."""
            nonlocal surface, last, frame
            if full():
                return
            now = moment(state)
            if now is None or now != last or any(animation.playing for animation in ctx.animations):
                surface, last, frame = paint(root, ctx, state), now, None
            if clicks:
                shown = surface.copy()
                draw_mouse(shown, mouse, ring, color)
                film.write(film.fit(shown))
                return
            if frame is None:
                frame = film.fit(surface)
            film.write(frame)

        while not state.is_done() and not full():
            program = turn()
            action = program(state)
            if action is None or not state.can_apply(action):
                raise ValueError(f"the program of player {current_player(state)} did not choose a legal action")
            path_of_mouse = None
            if clicks and not state.busy:
                # what is clicked is in the frame of now, not in the last one
                surface, last, frame = paint(root, ctx, state), moment(state), None
                path_of_mouse = find_clicks(root, ctx, state, action)
            if path_of_mouse is None:
                for _ in range(delay):
                    show()
                state.step(action)
                if delay == 0:
                    show()
                continue
            for number, (place, button, effect) in enumerate(path_of_mouse):
                start = mouse
                for step in range(1, delay + 1):
                    part = step / delay
                    part = part * part * (3 - 2 * part)
                    mouse = tuple(a + (b - a) * part for a, b in zip(start, place))
                    show()
                mouse = place
                color = "yellow" if button == 1 else "orange"
                growing = max(1, round(RING * fps))
                for step in range(1, growing + 1):
                    show(RING_SIZE * step // growing, color)
                if number + 1 < len(path_of_mouse):
                    effect()
                else:
                    state.step(action)
                    turn()
                for _ in range(max(1, round(RING_AFTER * fps))):
                    show(RING_SIZE, color)
        for _ in range(END * fps):
            show()
        film.close()
    except BaseException:
        if film is not None:
            film.abandon()
        raise
    finally:
        state.before_step = None
        state.busy = False
    return surface
