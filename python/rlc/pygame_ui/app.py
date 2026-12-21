import pygame

from .events import dispatch, hover
from .nodes import Context, Theme


def run(root, current, step=None, title="rlc", theme=None, fps=30, frames=None, state=None):
    """Draws root for the value current() returns, calling step before each
    frame, until the window is closed or, when given, for frames frames."""
    theme = theme or Theme()
    pygame.display.init()
    pygame.font.init()
    try:
        ctx = Context(theme)
        surface = pygame.display.set_mode(window_size(root, current(), ctx))
        pygame.display.set_caption(title)
        clock = pygame.time.Clock()
        draw(surface, root, current(), ctx, state)
        pointing = False
        frame = 0
        while frames is None or frame < frames:
            events = pygame.event.get()
            if any(event.type == pygame.QUIT for event in events):
                break
            # After a move the old hit rectangles may no longer be valid.
            moved = state is not None and any(
                dispatch(ctx, state, event)
                for event in events if event.type == pygame.MOUSEBUTTONDOWN
            )
            if step and not moved:
                step()
            # the window follows the size of what it shows, which changes
            # with the length of vectors
            wanted = window_size(root, current(), ctx)
            if wanted != surface.get_size():
                surface = pygame.display.set_mode(wanted)
            draw(surface, root, current(), ctx, state)
            if state is not None and pygame.mouse.get_focused():
                active = hover(surface, ctx, pygame.mouse.get_pos())
                if active != pointing:
                    pointing = active
                    try:
                        pygame.mouse.set_cursor(
                            pygame.SYSTEM_CURSOR_HAND if active else pygame.SYSTEM_CURSOR_ARROW
                        )
                    except pygame.error:
                        pass  # Some SDL drivers have no system cursors.
            pygame.display.flip()
            clock.tick(fps)
            frame += 1
        return surface.copy()
    finally:
        pygame.quit()


def window_size(root, value, ctx):
    """The size of a window showing root for value, padding included."""
    pad = ctx.theme.padding
    width, height = root.measure(value, ctx)
    return (max(1, width + 2 * pad), max(1, height + 2 * pad))


def draw(surface, root, value, ctx, state=None):
    """Lays root out for value inside the padding of surface and draws it."""
    pad = ctx.theme.padding
    root.place(pygame.Rect((pad, pad), root.measure(value, ctx)))
    ctx.state = state
    ctx.targets.clear()
    surface.fill(ctx.theme.background)
    root.draw(surface, value, ctx)
