"""Private handoff for a shared screen. Never lay out the game behind the cover."""
import pygame
from .base import current_player, dispatch, draw, window_size


class Hotseat:
    def __init__(self, state, ctx, players=None):
        self.state = state
        self.ctx = ctx
        self.players = players
        self.confirmed = None
        self.button = pygame.Rect(80, 68, 240, 40)
        self.update()

    def update(self):
        seat = current_player(self.state)
        self.automatic = self.players is not None and self.players.update() is not None
        if self.automatic or seat != self.confirmed:
            self.confirmed = None
        self.seat = seat
        self.covered = self.automatic or seat != self.confirmed
        self.state.busy = self.covered
        self.ctx.viewer = self.confirmed
        if self.covered:
            self.ctx.targets.clear()
            self.ctx.tooltips.clear()
            self.ctx.hints.clear()
            self.ctx.views.clear()
            self.ctx.blockers.clear()

    def click(self, event):
        if self.covered:
            if not self.automatic and event.button == 1 and self.button.collidepoint(event.pos):
                self.confirmed = self.seat
                self.update()
                return True
            return False
        moved = dispatch(self.ctx, self.state, event)
        self.update()
        return moved

    def size(self, root):
        if self.covered:
            return (400, 128)
        return window_size(root, self.state.state, self.ctx, self.state)

    def paint(self, surface, root):
        if not self.covered:
            draw(surface, root, self.state.state, self.ctx, self.state)
            return
        surface.fill(self.ctx.theme.background)
        title = "Please wait" if self.automatic else f"Pass the screen to player {self.seat}"
        label = self.ctx.render(title)
        surface.blit(label, label.get_rect(center=(200, 36)))
        if not self.automatic:
            pygame.draw.rect(surface, self.ctx.theme.text, self.button, 2)
            ready = self.ctx.render("Ready")
            surface.blit(ready, ready.get_rect(center=self.button.center))
