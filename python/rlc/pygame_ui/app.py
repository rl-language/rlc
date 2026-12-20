import pygame

from .nodes import Context, Theme


def run(root, current, step=None, title="rlc", theme=None, fps=30, frames=None):
    """Draws root for the value current() returns, calling step before each
    frame, until the window is closed or, when given, for frames frames."""
    theme = theme or Theme()
    pygame.display.init()
    pygame.font.init()
    try:
        ctx = Context(theme)
        pad = theme.padding
        size = root.measure(current(), ctx)
        surface = pygame.display.set_mode((size[0] + 2 * pad, size[1] + 2 * pad))
        pygame.display.set_caption(title)
        clock = pygame.time.Clock()
        frame = 0
        while frames is None or frame < frames:
            if any(event.type == pygame.QUIT for event in pygame.event.get()):
                break
            if step:
                step()
            draw(surface, root, current(), ctx)
            pygame.display.flip()
            clock.tick(fps)
            frame += 1
        return surface.copy()
    finally:
        pygame.quit()


def draw(surface, root, value, ctx):
    """Lays root out for value inside the padding of surface and draws it."""
    pad = ctx.theme.padding
    root.place(pygame.Rect((pad, pad), root.measure(value, ctx)))
    surface.fill(ctx.theme.background)
    root.draw(surface, value, ctx)
